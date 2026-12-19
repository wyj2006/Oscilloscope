// SPDX-License-Identifier: GPL-2.0-only
/*
 * mydisplay - DRM/KMS driver for the oscilloscope PL display controller
 *
 * Hardware (see hardware/src/display_controller_1_0):
 *   - fixed 1280x720@60 DVI/HDMI output, pixel clock 74.25 MHz
 *   - reads pixels from DDR through an AXI4 master (HP0)
 *   - AXI4-Lite register slave at 0x40000000, 128 bytes:
 *       0x00  FB_BASE    32-bit physical address of the frame to scan
 *       0x04  IRQ_EN     bit0: frame-start interrupt enable
 *       0x08  IRQ_STATUS bit0: frame-start flag, write 0 to clear
 *   - one level-high interrupt, IRQ_F2P[0] = SPI 61
 *
 * The controller latches FB_BASE at the start of every frame, so writing
 * FB_BASE is safe at any time and the new buffer is used from the next
 * frame.  The frame-start interrupt is used as the KMS vblank event, which
 * is what makes page flip (and therefore Qt's double buffering) work.
 *
 * The pixel format is XRGB8888: one 32-bit word per pixel, the controller
 * uses bits [23:0] as R/G/B and ignores the upper byte.
 */

#include <linux/dma-mapping.h>
#include <linux/io.h>
#include <linux/module.h>
#include <linux/platform_device.h>

#include <drm/clients/drm_client_setup.h>
#include <drm/drm_atomic_helper.h>
#include <drm/drm_connector.h>
#include <drm/drm_device.h>
#include <drm/drm_drv.h>
#include <drm/drm_fb_dma_helper.h>
#include <drm/drm_fbdev_dma.h>
#include <drm/drm_fourcc.h>
#include <drm/drm_framebuffer.h>
#include <drm/drm_gem_dma_helper.h>
#include <drm/drm_gem_framebuffer_helper.h>
#include <drm/drm_mode_config.h>
#include <drm/drm_modes.h>
#include <drm/drm_module.h>
#include <drm/drm_probe_helper.h>
#include <drm/drm_simple_kms_helper.h>
#include <drm/drm_vblank.h>

#define MYDISP_REG_FB_BASE 0x00
#define MYDISP_REG_IRQ_EN 0x04
#define MYDISP_REG_IRQ_STATUS 0x08

#define MYDISP_HACTIVE 1280
#define MYDISP_VACTIVE 720
#define MYDISP_PIXEL_CLOCK_KHZ 74250

struct mydisp {
    struct drm_device drm;
    struct drm_simple_display_pipe pipe;
    struct drm_connector connector;
    void __iomem *regs;
};

static inline struct mydisp *
pipe_to_mydisp(struct drm_simple_display_pipe *pipe)
{
    return container_of(pipe, struct mydisp, pipe);
}

/*
 * Fixed mode, matching the compile-time timing parameters in
 * display_controller.sv / video_generator.sv (CEA-861 720p60):
 *
 *   H: 1280 active + 110 front + 40 sync + 220 back = 1650
 *   V:  720 active +   5 front +  5 sync +  20 back =  750
 *   pixel clock = 1650 * 750 * 60 = 74.25 MHz
 */
static const struct drm_display_mode mydisp_mode = {
    .clock = MYDISP_PIXEL_CLOCK_KHZ,
    .hdisplay = MYDISP_HACTIVE,
    .hsync_start = MYDISP_HACTIVE + 110,
    .hsync_end = MYDISP_HACTIVE + 110 + 40,
    .htotal = MYDISP_HACTIVE + 110 + 40 + 220,
    .vdisplay = MYDISP_VACTIVE,
    .vsync_start = MYDISP_VACTIVE + 5,
    .vsync_end = MYDISP_VACTIVE + 5 + 5,
    .vtotal = MYDISP_VACTIVE + 5 + 5 + 20,
    .flags = DRM_MODE_FLAG_PHSYNC | DRM_MODE_FLAG_PVSYNC,
};

static int mydisp_connector_get_modes(struct drm_connector *connector)
{
    struct drm_display_mode *mode;

    mode = drm_mode_duplicate(connector->dev, &mydisp_mode);
    if (!mode) return -ENOMEM;

    mode->type = DRM_MODE_TYPE_DRIVER | DRM_MODE_TYPE_PREFERRED;
    drm_mode_set_name(mode);
    drm_mode_probed_add(connector, mode);

    return 1;
}

static const struct drm_connector_helper_funcs mydisp_connector_helper_funcs = {
    .get_modes = mydisp_connector_get_modes,
};

static const struct drm_connector_funcs mydisp_connector_funcs = {
    .reset = drm_atomic_helper_connector_reset,
    .fill_modes = drm_helper_probe_single_connector_modes,
    .destroy = drm_connector_cleanup,
    .atomic_duplicate_state = drm_atomic_helper_connector_duplicate_state,
    .atomic_destroy_state = drm_atomic_helper_connector_destroy_state,
};

static enum drm_mode_status
mydisp_pipe_mode_valid(struct drm_simple_display_pipe *pipe,
                       const struct drm_display_mode *mode)
{
    if (mode->hdisplay != MYDISP_HACTIVE || mode->vdisplay != MYDISP_VACTIVE)
        return MODE_BAD;

    if (mode->htotal != mydisp_mode.htotal
        || mode->vtotal != mydisp_mode.vtotal)
        return MODE_BAD;

    if (mode->clock != MYDISP_PIXEL_CLOCK_KHZ) return MODE_NOCLOCK;

    return MODE_OK;
}

/*
 * Called from the atomic commit tail.  The hardware samples FB_BASE at the
 * next frame start, so there is no need to wait for vblank here.
 */
static void mydisp_pipe_update(struct drm_simple_display_pipe *pipe,
                               struct drm_plane_state *old_state)
{
    struct mydisp *d = pipe_to_mydisp(pipe);
    struct drm_framebuffer *fb = pipe->plane.state->fb;
    struct drm_gem_dma_object *gem;

    if (!fb) return;

    gem = drm_fb_dma_get_gem_obj(fb, 0);
    if (WARN_ON(!gem)) return;

    writel((u32)gem->dma_addr, d->regs + MYDISP_REG_FB_BASE);
    /*
     * Flush the posted AXI-Lite write before the atomic commit arms the
     * page-flip event, so the event cannot be delivered before the
     * hardware has seen the new address.
     */
    readl(d->regs + MYDISP_REG_FB_BASE);
}

static void mydisp_pipe_enable(struct drm_simple_display_pipe *pipe,
                               struct drm_crtc_state *crtc_state,
                               struct drm_plane_state *plane_state)
{
    struct mydisp *d = pipe_to_mydisp(pipe);
    struct drm_gem_dma_object *gem;

    /* Make sure the first frame scans a valid buffer. */
    if (plane_state && plane_state->fb)
    {
        gem = drm_fb_dma_get_gem_obj(plane_state->fb, 0);
        if (gem)
        {
            writel((u32)gem->dma_addr, d->regs + MYDISP_REG_FB_BASE);
            readl(d->regs + MYDISP_REG_FB_BASE);
        }
    }

    /* Drop a stale frame-start flag before unmasking the interrupt. */
    if (readl(d->regs + MYDISP_REG_IRQ_STATUS))
        writel(0, d->regs + MYDISP_REG_IRQ_STATUS);

    drm_crtc_vblank_on(&pipe->crtc);
    writel(1, d->regs + MYDISP_REG_IRQ_EN);
    readl(d->regs + MYDISP_REG_IRQ_EN);
}

static void mydisp_pipe_disable(struct drm_simple_display_pipe *pipe)
{
    struct mydisp *d = pipe_to_mydisp(pipe);

    writel(0, d->regs + MYDISP_REG_IRQ_EN);
    readl(d->regs + MYDISP_REG_IRQ_EN);
    writel(0, d->regs + MYDISP_REG_IRQ_STATUS);
    drm_crtc_vblank_off(&pipe->crtc);
}

/*
 * The controller walks the framebuffer as one contiguous 1280-pixel-wide
 * image; it has no stride or offset register.  Reject anything that is not
 * a tightly packed 1280x720 XRGB8888 buffer (dumb buffers always are).
 */
static int mydisp_pipe_check(struct drm_simple_display_pipe *pipe,
                             struct drm_plane_state *plane_state,
                             struct drm_crtc_state *crtc_state)
{
    struct drm_framebuffer *fb = plane_state->fb;

    if (!fb) return 0;

    if (fb->pitches[0] != MYDISP_HACTIVE * 4 || fb->offsets[0] != 0)
        return -EINVAL;

    return 0;
}

static const struct drm_simple_display_pipe_funcs mydisp_pipe_funcs = {
    .mode_valid = mydisp_pipe_mode_valid,
    .enable = mydisp_pipe_enable,
    .disable = mydisp_pipe_disable,
    .update = mydisp_pipe_update,
    .check = mydisp_pipe_check,
};

static irqreturn_t mydisp_irq(int irq, void *data)
{
    struct mydisp *d = data;

    if (!readl(d->regs + MYDISP_REG_IRQ_STATUS)) return IRQ_NONE;

    /* Level interrupt: clear the PL flag before returning. */
    writel(0, d->regs + MYDISP_REG_IRQ_STATUS);
    drm_crtc_handle_vblank(&d->pipe.crtc);

    return IRQ_HANDLED;
}

static const u32 mydisp_formats[] = {
    DRM_FORMAT_XRGB8888,
    DRM_FORMAT_ARGB8888,
};

static const struct drm_mode_config_funcs mydisp_mode_config_funcs = {
    .fb_create = drm_gem_fb_create,
    .atomic_check = drm_atomic_helper_check,
    .atomic_commit = drm_atomic_helper_commit,
};

DEFINE_DRM_GEM_DMA_FOPS(mydisp_fops);

static const struct drm_driver mydisp_drm_driver = {
    .driver_features = DRIVER_MODESET | DRIVER_GEM | DRIVER_ATOMIC,
    .name = "mydisplay",
    .desc = "Oscilloscope PL display controller",
    .major = 1,
    .minor = 0,
    .patchlevel = 0,
    .fops = &mydisp_fops,
    DRM_GEM_DMA_DRIVER_OPS,
    DRM_FBDEV_DMA_DRIVER_OPS,
};

static int mydisp_probe(struct platform_device *pdev)
{
    struct mydisp *d;
    int irq, ret;

    d = devm_drm_dev_alloc(&pdev->dev, &mydisp_drm_driver, struct mydisp, drm);
    if (IS_ERR(d)) return PTR_ERR(d);

    d->regs = devm_platform_ioremap_resource(pdev, 0);
    if (IS_ERR(d->regs)) return PTR_ERR(d->regs);

    ret = drmm_mode_config_init(&d->drm);
    if (ret) return ret;

    d->drm.mode_config.min_width = 0;
    d->drm.mode_config.min_height = 0;
    d->drm.mode_config.max_width = MYDISP_HACTIVE;
    d->drm.mode_config.max_height = MYDISP_VACTIVE;
    d->drm.mode_config.funcs = &mydisp_mode_config_funcs;

    /* The AXI master can only address the lower 4 GiB of DDR. */
    ret = dma_set_mask_and_coherent(&pdev->dev, DMA_BIT_MASK(32));
    if (ret) return ret;

    ret = drm_connector_init(&d->drm, &d->connector, &mydisp_connector_funcs,
                             DRM_MODE_CONNECTOR_HDMIA);
    if (ret) return ret;

    drm_connector_helper_add(&d->connector, &mydisp_connector_helper_funcs);

    /*
     * This also attaches the connector to the encoder.  Do not call
     * drm_connector_attach_encoder() again.
     */
    ret = drm_simple_display_pipe_init(
        &d->drm, &d->pipe, &mydisp_pipe_funcs, mydisp_formats,
        ARRAY_SIZE(mydisp_formats), NULL, &d->connector);
    if (ret) return ret;

    irq = platform_get_irq(pdev, 0);
    if (irq < 0) return irq;

    /*
     * The PL interrupt is masked (IRQ_EN=0) until mydisp_pipe_enable(),
     * so requesting it here cannot race with drm_crtc_vblank_on().
     */
    ret = devm_request_irq(&pdev->dev, irq, mydisp_irq, 0, dev_name(&pdev->dev),
                           d);
    if (ret) return ret;

    drm_mode_config_reset(&d->drm);
    drmm_kms_helper_poll_init(&d->drm);

    platform_set_drvdata(pdev, d);

    ret = drm_dev_register(&d->drm, 0);
    if (ret) return ret;

    /* Creates /dev/fb0 (mydisplaydrmfb) in addition to /dev/dri/card0. */
    drm_client_setup_with_fourcc(&d->drm, DRM_FORMAT_XRGB8888);

    dev_info(&pdev->dev, "mydisplay: %ux%u@60, irq=%d\n", MYDISP_HACTIVE,
             MYDISP_VACTIVE, irq);

    return 0;
}

static void mydisp_remove(struct platform_device *pdev)
{
    struct mydisp *d = platform_get_drvdata(pdev);

    drm_dev_unregister(&d->drm);
    drm_atomic_helper_shutdown(&d->drm);
}

static const struct of_device_id mydisp_of_match[] = {
    {.compatible = "xlnx,display-controller-1.0"},
    {}};
MODULE_DEVICE_TABLE(of, mydisp_of_match);

static struct platform_driver mydisp_platform_driver = {
    .probe = mydisp_probe,
    .remove = mydisp_remove,
    .driver =
        {
            .name = "mydisplay",
            .of_match_table = mydisp_of_match,
        },
};

drm_module_platform_driver(mydisp_platform_driver);

MODULE_AUTHOR("YongjianWang");
MODULE_DESCRIPTION("DRM/KMS driver for the oscilloscope PL display controller");
MODULE_LICENSE("GPL");
