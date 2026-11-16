SUMMARY = "Codex toolbox extension for OneKVM"
LICENSE = "GPL-3.0-only"
LIC_FILES_CHKSUM = "file://LICENSE;md5=1ebbd3e34237af26da5dc08a4e440464"
PR = "r1"

ONEKVM_COMPONENT_GIT_URI ??= "git://github.com/onekvm/onekvm-extension-terminal.git;protocol=https;branch=main"
ONEKVM_COMPONENT_SRCREV ??= ""
SRC_URI = "${ONEKVM_COMPONENT_GIT_URI}"
SRCREV = "${ONEKVM_COMPONENT_SRCREV}"

inherit cmake onekvm-extension onekvm-web

ONEKVM_EXTENSION_ID = "codex"
ONEKVM_EXTENSION_API_VERSION = "2"
ONEKVM_EXTENSION_MANIFEST_TEMPLATE = "${S}/codex/manifest.json.in"

EXTRA_OECMAKE += " \
    -DBUILD_TESTING=OFF \
    -DONEKVM_TERMINAL_APP=codex \
    -DCMAKE_INSTALL_PREFIX=${ONEKVM_EXTENSION_ROOT} \
    -DONEKVM_EXTENSION_VERSION=${PV} \
    -DONEKVM_EXTENSION_ARCH=${TARGET_ARCH} \
    -DONEKVM_WEB_DIST_DIR=${ONEKVM_WEB_BUILD_DIR}/web/dist \
"

do_compile:prepend() {
    onekvm_web_build
}

RDEPENDS:${PN} += " \
    openai-codex (>= 0.167.0) \
    onekvm-extension-host (>= 0.1.0-r36) \
    onekvm-core (>= 0.1.0-r115) \
    onekvm-ui (>= 0.1.0-r67) \
"
