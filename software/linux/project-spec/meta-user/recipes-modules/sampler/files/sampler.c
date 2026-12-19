#include <linux/completion.h>
#include <linux/dma-mapping.h>
#include <linux/interrupt.h>
#include <linux/jiffies.h>
#include <linux/kernel.h>
#include <linux/miscdevice.h>
#include <linux/of.h>
#include <linux/platform_device.h>

#define SAMPLER_SET_SAMPLE_SIZE 0

#define MAX_SAMPLE_SIZE 32768
#define MAX_CACHE_SIZE (MAX_SAMPLE_SIZE * 4 * 3)

#define REG_SAMPLE_EN 0
#define REG_CACHE_BASE 4
#define REG_TRIGGER_POS 8
#define REG_SAMPLE_SIZE 12
#define REG_IRQ_EN 16
#define REG_IRQ_STATUS 20

struct sampler {
    struct miscdevice misc;
    void __iomem *reg_base;

    u32 *buf;
    dma_addr_t cache_base;
    u32 sample_size;

    u32 trigger_pos;
    struct completion done;
};

static void sampler_stop(struct sampler *sampler)
{
    iowrite32(0, sampler->reg_base + REG_SAMPLE_EN);
    iowrite32(0, sampler->reg_base + REG_IRQ_EN);
    iowrite32(0, sampler->reg_base + REG_IRQ_STATUS);
}

static irqreturn_t sampler_irq(int irq, void *data)
{
    struct sampler *sampler = data;

    u32 status = ioread32(sampler->reg_base + REG_IRQ_STATUS);
    if (!status) return IRQ_NONE;

    sampler->trigger_pos = ioread32(sampler->reg_base + REG_TRIGGER_POS);

    iowrite32(0, sampler->reg_base + REG_IRQ_STATUS);

    complete(&sampler->done);

    return IRQ_HANDLED;
}

static ssize_t sampler_read(struct file *file, char __user *to, size_t count,
                            loff_t *ppos)
{
    struct miscdevice *misc = file->private_data;
    struct sampler *sampler = container_of(misc, struct sampler, misc);

    u32 bytes = sampler->sample_size * sizeof(sampler->buf[0]);
    if (count < bytes * 3 + 4) return -EINVAL;

    reinit_completion(&sampler->done);

    iowrite32(sampler->cache_base, sampler->reg_base + REG_CACHE_BASE);
    iowrite32(sampler->sample_size, sampler->reg_base + REG_SAMPLE_SIZE);
    iowrite32(1, sampler->reg_base + REG_IRQ_EN);
    iowrite32(1, sampler->reg_base + REG_SAMPLE_EN);

    int ret = wait_for_completion_interruptible_timeout(&sampler->done,
                                                        msecs_to_jiffies(5000));
    if (ret == 0)
    {
        sampler_stop(sampler);
        return -ETIMEDOUT;
    }

    if (ret < 0)
    {
        sampler_stop(sampler);
        return ret;
    }

    u32 cache_index = (sampler->trigger_pos >> 28) & 0b11;
    u32 write_index = sampler->trigger_pos & 0xfffffff;

    if (copy_to_user(to, &(u32){sampler->sample_size + write_index}, 4))
        return -EFAULT;
    if (copy_to_user(
            to + 4, sampler->buf + (cache_index + 2) % 3 * sampler->sample_size,
            bytes))
        return -EFAULT;
    if (copy_to_user(to + 4 + bytes,
                     sampler->buf + cache_index * sampler->sample_size, bytes))
        return -EFAULT;
    if (copy_to_user(
            to + 4 + bytes * 2,
            sampler->buf + (cache_index + 1) % 3 * sampler->sample_size, bytes))
        return -EFAULT;

    return bytes * 3 + 4;
}

static int sampler_release(struct inode *inode, struct file *file)
{
    struct miscdevice *misc = file->private_data;
    struct sampler *sampler = container_of(misc, struct sampler, misc);

    sampler_stop(sampler);

    return 0;
}

static long sampler_ioctl(struct file *file, unsigned int cmd,
                          unsigned long arg)
{
    struct miscdevice *misc = file->private_data;
    struct sampler *sampler = container_of(misc, struct sampler, misc);

    u32 words;
    long ret = 0;

    switch (cmd)
    {
    case SAMPLER_SET_SAMPLE_SIZE:
        if (copy_from_user(&words, (void __user *)arg, sizeof(words)))
            return -EFAULT;
        if (words == 0 || words > MAX_SAMPLE_SIZE || words % 16) return -EINVAL;
        sampler->sample_size = words;
        break;
    default: ret = -ENOTTY;
    }
    return ret;
}

static const struct file_operations sampler_fops = {
    .owner = THIS_MODULE,
    .read = sampler_read,
    .release = sampler_release,
    .unlocked_ioctl = sampler_ioctl,
};

static int sampler_probe(struct platform_device *pdev)
{
    struct sampler *sampler =
        devm_kzalloc(&pdev->dev, sizeof(struct sampler), GFP_KERNEL);
    if (!sampler) return -ENOMEM;

    init_completion(&sampler->done);

    sampler->reg_base = devm_platform_ioremap_resource(pdev, 0);
    if (IS_ERR(sampler->reg_base)) return PTR_ERR(sampler->reg_base);
    sampler_stop(sampler);

    sampler->sample_size = 1024;
    sampler->buf = dma_alloc_coherent(&pdev->dev, MAX_CACHE_SIZE,
                                      &sampler->cache_base, GFP_KERNEL);
    if (!sampler->buf) return -ENOMEM;

    int ret;
    int irq = platform_get_irq(pdev, 0);
    if (irq < 0)
    {
        ret = irq;
        goto error;
    }

    ret = devm_request_irq(&pdev->dev, irq, sampler_irq, 0,
                           dev_name(&pdev->dev), sampler);
    if (ret) goto error;

    sampler->misc.minor = MISC_DYNAMIC_MINOR;
    sampler->misc.name = "sampler";
    sampler->misc.fops = &sampler_fops;
    sampler->misc.parent = &pdev->dev;
    ret = misc_register(&sampler->misc);
    if (ret) goto error;

    platform_set_drvdata(pdev, sampler);

    dev_info(&pdev->dev, "sampler: irq=%d", irq);

    return 0;
error:
    dma_free_coherent(&pdev->dev, MAX_CACHE_SIZE, sampler->buf,
                      sampler->cache_base);
    return ret;
}

static void sampler_remove(struct platform_device *pdev)
{
    struct sampler *sampler = platform_get_drvdata(pdev);

    misc_deregister(&sampler->misc);
    sampler_stop(sampler);
    dma_free_coherent(&pdev->dev, MAX_CACHE_SIZE, sampler->buf,
                      sampler->cache_base);
}

static const struct of_device_id sample_of_match[] = {
    {.compatible = "xlnx,sampler-1.0"},
    {},
};
MODULE_DEVICE_TABLE(of, sample_of_match);

static struct platform_driver sampler_driver = {
    .probe = sampler_probe,
    .remove = sampler_remove,
    .driver =
        {
            .name = "sampler",
            .of_match_table = sample_of_match,
        },
};
module_platform_driver(sampler_driver);

MODULE_AUTHOR("YongjianWang");
MODULE_DESCRIPTION("Driver for PL Sampler");
MODULE_LICENSE("GPL");
