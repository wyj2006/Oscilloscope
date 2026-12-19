#
# This file is the oscilloscope recipe.
#

SUMMARY = "Simple oscilloscope application"
SECTION = "PETALINUX/apps"
LICENSE = "MIT"
LIC_FILES_CHKSUM = "file://${COMMON_LICENSE_DIR}/MIT;md5=0835ade698e0bcf8506ecda2f7b4f302"

SRC_URI = "file://oscilloscope"

do_install() {
    install -d ${D}/${bindir}
    install -m 0755 ${WORKDIR}/oscilloscope ${D}/${bindir}
}

FILES:${PN} += "${bindir}/oscilloscope"
RDEPENDS:${PN} += "qt6"