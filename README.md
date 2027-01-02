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

### Codex extension

This repository also builds the independent `onekvm-extension-codex` package.
Enable **Codex** in Extensions, then open **Toolbox → Codex**. Advanced Settings
also has an **Open Codex** button; visiting settings alone does not start a session.
The UI uses the host's shared xterm.js runtime.

Each device allows one browser Codex session. Closing its window or leaving the
console ends that process and its process group. A disconnected session stays
disconnected until **New session** is pressed. Use Codex's `/resume` to reopen
saved conversations.

The launcher permanently switches the WebSocket server to the system `codex`
user before accepting browser input, clears inherited environment variables,
and sets `no_new_privs`. It always runs `/usr/bin/codex`, keeps Codex's normal
interactive approvals, and adds the local `onekvm` MCP STDIO transport. It does
not accept shell commands or a root mode from URL parameters or settings.
The manifest uses `host-unrestricted` only for startup account switching and
access to the existing `/var/lib/codex` HOME; the running server and agent have
the `codex` account's host filesystem, devices and network access.

Sign in or enter an API key in Codex on first launch. Credentials, configuration
and history belong to `/var/lib/codex/.codex`, separately from root's Codex
configuration. Root credentials are never copied. Model providers configured
for the `codex` account continue to work. Requires `openai-codex >= 0.167.0`
and the local MCP extension supplied by that package. Keep the MCP extension
enabled to use its tools.

To stage the alternative payload, pass `-DONEKVM_TERMINAL_APP=codex` with
`-DONEKVM_EXTENSION_VERSION=0.1.2` to CMake. For a device debug IPK:

```sh
cd ../onekvm-distro
ONEKVM_DEBUG_WORKTREES=onekvm-extension-terminal \
  make ONEKVM_MACHINE=onekvm-nanokvm build extension onekvm-extension-codex
```

The Codex recipe lives in this repository's `oe-recipes` layer. Publish this
source and update the component pin before including it in a release feed.
In a complete OneKVM workspace, `node tests/web-registration-test.mjs` checks
both browser entrypoints against the UI host's shared runtime contract.

### Terminal extension

`web/dist` is not committed. Build the browser entrypoints before packaging;
the OE recipes build them from the same sources:

```sh
pnpm install --frozen-lockfile
pnpm run build:web
cmake -S . -B build -DONEKVM_EXTENSION_VERSION=0.1.9 -DONEKVM_EXTENSION_ARCH=x86_64
cmake --build build
ctest --test-dir build --output-on-failure
```

Validate a staged payload with the extension example validator:

```sh
cmake --install build --prefix /tmp/terminal-stage
python3 ../onekvm-extension-example/skills/create-onekvm-extension/scripts/validate_manifest.py \
  manifest.json.in --version 0.1.9 --arch x86_64
python3 ../onekvm-extension-example/skills/create-onekvm-extension/scripts/validate_manifest.py \
  /tmp/terminal-stage/manifest.json --payload-root /tmp/terminal-stage
```
