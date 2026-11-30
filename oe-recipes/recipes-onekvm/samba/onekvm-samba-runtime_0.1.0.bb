SUMMARY = "Privileged runtime for the OneKVM Samba extension"
LICENSE = "MIT"
LIC_FILES_CHKSUM = "file://LICENSE;md5=3c35942c830dfe74afdd64f3eb8c0bb5"
PR = "r3"

# NanoKVM's installed opkg does not accept zstd-compressed data archives.
OPKGBUILDCMD = "opkg-build -Z gzip"

ONEKVM_COMPONENT_GIT_URI ??= "git://github.com/onekvm/onekvm-extension-samba.git;protocol=https;branch=main"
ONEKVM_COMPONENT_SRCREV ??= ""
SRC_URI = "${ONEKVM_COMPONENT_GIT_URI}"
SRCREV = "${ONEKVM_COMPONENT_SRCREV}"

DEPENDS = "json-c"

inherit systemd useradd

USERADD_PACKAGES = "${PN}"
GROUPADD_PARAM:${PN} = "--system onekvm-samba"

SYSTEMD_SERVICE:${PN} = "onekvm-samba-manager.service"
SYSTEMD_AUTO_ENABLE:${PN} = "enable"

do_configure[noexec] = "1"

do_compile() {
    oe_runmake -B -C ${S} onekvm-samba-manager \
        CXX="${CXX}" \
        CPPFLAGS="${CPPFLAGS}" \
        CXXFLAGS="${CXXFLAGS}" \
        LDFLAGS="${LDFLAGS}"
}

do_install() {
    oe_runmake -C ${S} \
        DESTDIR=${D} \
        PREFIX=${prefix} \
        LIBEXECDIR=${libexecdir} \
        install-runtime
}

RDEPENDS:${PN} = "onekvm-extension-storage-runtime-write cifs-utils json-c samba shadow systemd onekvm-kernel-module-cifs"

# The system tmpfiles service already ran before an online plugin install.
# Create writable paths before systemd's appended postinstall starts the
# manager and applies its mount namespace.
pkg_postinst:${PN}() {
    if [ -z "$D" ]; then
        systemd-tmpfiles --create ${nonarch_libdir}/tmpfiles.d/onekvm-samba.conf
    fi
}

FILES:${PN} = " \
    ${libexecdir}/onekvm-samba-manager \
    ${systemd_system_unitdir}/onekvm-samba-manager.service \
    ${systemd_system_unitdir}/onekvm-samba-smbd.service \
    ${nonarch_libdir}/tmpfiles.d/onekvm-samba.conf \
"
