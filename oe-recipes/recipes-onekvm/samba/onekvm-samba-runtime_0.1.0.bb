SUMMARY = "Privileged runtime for the OneKVM Samba extension"
LICENSE = "MIT"
LIC_FILES_CHKSUM = "file://LICENSE;md5=3c35942c830dfe74afdd64f3eb8c0bb5"
PR = "r3"

ONEKVM_COMPONENT_GIT_URI ??= "git://github.com/onekvm/onekvm-extension-samba.git;protocol=https;branch=main"
ONEKVM_COMPONENT_SRCREV ??= ""
SRC_URI = "${ONEKVM_COMPONENT_GIT_URI}"
SRCREV = "${ONEKVM_COMPONENT_SRCREV}"

DEPENDS = "json-c"

OPKGBUILDCMD = "opkg-build -Z gzip"
ONEKVM_SAMBA_RUNTIME_ROOT = "/data/onekvm/privileged-runtimes/onekvm-samba-runtime"
PACKAGE_ADD_METADATA_IPK:${PN} = "X-OneKVM-Privileged-Runtime: samba"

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
        RUNTIME_ROOT=${ONEKVM_SAMBA_RUNTIME_ROOT} \
        install-runtime
}

RDEPENDS:${PN} = "onekvm-extension-storage-runtime-write cifs-utils samba shadow systemd onekvm-kernel-module-cifs"

python onekvm_samba_assert_scriptless() {
    import oe.packagedata

    pn = d.getVar("PN")
    metadata = oe.packagedata.read_subpkgdata(pn, d)
    for script in ("pkg_preinst", "pkg_postinst", "pkg_prerm", "pkg_postrm"):
        if metadata.get("%s:%s" % (script, pn), "").strip():
            bb.fatal("%s: privileged Samba runtime may not define %s" % (pn, script))
}

do_package_write_ipk[prefuncs] += "onekvm_samba_assert_scriptless"

PACKAGES = "${PN}-dbg ${PN}"
FILES:${PN}-dbg = "${ONEKVM_SAMBA_RUNTIME_ROOT}/bin/.debug"
FILES:${PN} = "${ONEKVM_SAMBA_RUNTIME_ROOT}"
