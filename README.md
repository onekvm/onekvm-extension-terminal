# OneKVM Terminal extension

This extension exposes one authenticated shell in two places:

- a floating **Terminal** item in the console Toolbox;
- the **Terminal** page in Advanced Settings.

Both surfaces use the OneKVM UI's shared xterm.js runtime and connect to the
same session-protected WebSocket PTY service. Advanced Settings also selects
whether new shells run as `onekvm-extension` or `root`, and configures the
complete terminal theme shared by both surfaces. Presets and a fully custom
interface/ANSI palette are available; the default is white text on black. Its
terminal preview connects only after the user presses the centered connect
button. Root PTYs use the system `login` stack, including its MOTD; unprivileged PTYs
start an interactive login shell because `onekvm-extension` is intentionally a
non-login service account. Both modes load `/etc/profile`.

The extension declares `host-unrestricted` because its PTY service must be
able to start either identity. When root mode is selected, the login session
has the host's unrestricted root filesystem, devices, network, capabilities,
namespaces, and resources. The service drops non-root sessions to the
`onekvm-extension` account as before.

## Build and test

Build the browser entrypoints before packaging:

```sh
npm ci
npm run build:web
cmake -S . -B build -DONEKVM_EXTENSION_VERSION=0.1.8 -DONEKVM_EXTENSION_ARCH=x86_64
cmake --build build
ctest --test-dir build --output-on-failure
```

Validate a staged payload with the extension example validator:

```sh
cmake --install build --prefix /tmp/terminal-stage
python3 ../onekvm-extension-example/skills/create-onekvm-extension/scripts/validate_manifest.py \
  manifest.json.in --version 0.1.8 --arch x86_64
python3 ../onekvm-extension-example/skills/create-onekvm-extension/scripts/validate_manifest.py \
  /tmp/terminal-stage/manifest.json --payload-root /tmp/terminal-stage
```
