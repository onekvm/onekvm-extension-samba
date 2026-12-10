SUMMARY = "OneKVM Samba server and remote gateway extension"
LICENSE = "MIT"
LIC_FILES_CHKSUM = "file://LICENSE;md5=3c35942c830dfe74afdd64f3eb8c0bb5"
PR = "r3"

ONEKVM_COMPONENT_GIT_URI ??= "git://github.com/onekvm/onekvm-extension-samba.git;protocol=https;branch=main"
ONEKVM_COMPONENT_SRCREV ??= ""
SRC_URI = "${ONEKVM_COMPONENT_GIT_URI}"
SRCREV = "${ONEKVM_COMPONENT_SRCREV}"

DEPENDS = "json-c"

inherit onekvm-extension

ONEKVM_EXTENSION_ID = "samba"
ONEKVM_EXTENSION_API_VERSION = "2"
ONEKVM_EXTENSION_MANIFEST_TEMPLATE = "${S}/manifest.json.in"

do_configure[noexec] = "1"

do_compile() {
    oe_runmake -B -C ${S} onekvm-extension-samba \
        CXX="${CXX}" \
        CPPFLAGS="${CPPFLAGS}" \
        CXXFLAGS="${CXXFLAGS}" \
        LDFLAGS="${LDFLAGS}"
}

do_install() {
    oe_runmake -C ${S} \
        DESTDIR=${D} \
        EXTENSION_ROOT=${ONEKVM_EXTENSION_ROOT} \
        VERSION=${PV} \
        ARCH=${TARGET_ARCH} \
        install-extension
}

RDEPENDS:${PN} += "onekvm-samba-runtime (>= ${EXTENDPKGV}) onekvm-kernel-module-cifs onekvm-extension-dedicated-account onekvm-extension-dedicated-ipc"
