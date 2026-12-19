#
# This file is the qt6 recipe.
#

SUMMARY = "Simple qt6 application"
SECTION = "PETALINUX/apps"
LICENSE = "MIT"
LIC_FILES_CHKSUM = "file://${COMMON_LICENSE_DIR}/MIT;md5=0835ade698e0bcf8506ecda2f7b4f302"

SRC_URI = "file://qt6.tar.gz file://segoeui.ttf file://env.sh"

do_install() {
    install -d ${D}/usr/local/qt6
    cp -r ${WORKDIR}/qt6/. ${D}/usr/local/qt6/

    rm -rf ${D}/usr/local/qt6/mkspecs
    rm -f  ${D}/usr/local/qt6/lib/*.a \
           ${D}/usr/local/qt6/lib/*.prl \
           ${D}/usr/local/qt6/lib/*.so

    install -d ${D}/usr/local/qt6/lib/fonts
    install -m 0644 ${WORKDIR}/segoeui.ttf ${D}/usr/local/qt6/lib/fonts/

    install -d ${D}${sysconfdir}/profile.d
    install -m 0644 ${WORKDIR}/env.sh ${D}${sysconfdir}/profile.d/env.sh
}

FILES:${PN} += "/usr/local/qt6"
RDEPENDS:${PN} += "libdrm"