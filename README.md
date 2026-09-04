# OneKVM Samba extension

This extension provides three related features from Advanced Settings:

- an SMB server for selected user-data directories;
- Samba account management;
- remote SMB gateways, optionally exposed to OneKVM as `virtual-media` directories.

The browser-facing extension runs without elevated privileges. Its CLI sends validated JSON over `/run/onekvm-samba/control.sock` to `onekvm-samba-manager`, a small privileged runtime responsible for account changes, `smbd`, and CIFS mounts. The runtime directory is traversable by the extension group, while the control socket itself is writable only by root and that group. Password method arguments are marked `secret`; the extension host validates them from stdin without copying them into process arguments.

Integrated shares cannot be deleted, but may be disabled or made read-only. Custom server shares are restricted to existing directories beneath `/mnt/storage` in both the UI and runtime.

Remote gateways mount beneath `/data/onekvm/app-data/samba/gateways`. A gateway is published in `directories-output.json` only while it is enabled, successfully mounted, and marked for virtual media. The generated catalog entry uses `kind: "virtual-media"`, `location: "data"`, and a read-only path.

Gateway support requires `mount.cifs` and a kernel with `CONFIG_CIFS`. If either is absent, the configuration remains saved and the UI reports the missing capability; no virtual-media path is published.

Build with `make`. OpenEmbedded recipes in `onekvm-distro` are the supported way to package the runtime and extension for NanoKVM images.
