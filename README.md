# OneKVM Samba extension

This extension provides three related features from Advanced Settings:

- an SMB server for selected user-data directories;
- Samba account management;
- remote SMB gateways, optionally exposed to OneKVM as `virtual-media` directories.

The browser-facing extension runs without elevated privileges. Its CLI sends validated JSON over `/run/onekvm/samba/control.sock` to `onekvm-samba-manager`, a small privileged runtime responsible for account changes, `smbd`, and CIFS mounts. The runtime directory is traversable by the extension group, while the control socket itself is writable only by root and that group. Password method arguments are marked `secret`; the extension host validates them from stdin without copying them into process arguments.

Integrated shares cannot be deleted, but may be disabled or made read-only. Custom server shares are restricted to existing directories beneath `/mnt/storage` in both the UI and runtime.

Remote gateways mount beneath `/data/onekvm/app-data/samba/gateways`. A gateway is published in `directories-output.json` only while it is enabled, successfully mounted, and marked for virtual media. The generated catalog entry uses `kind: "virtual-media"`, `location: "data"`, and a read-only path.

Installing the extension also installs `cifs-utils` and the target machine's `onekvm-kernel-module-cifs` package, including the CIFS helper modules. The extension host loads `cifs` before enabling the plugin; these modules need not be installed in the base image. The target kernel must enable `CONFIG_CIFS`. If support is absent, the configuration remains saved and the UI reports the missing capability; no virtual-media path is published.

Install Samba from the OneKVM release-signed package feed. The host creates its system group and private directories before starting the manager. Uninstalling removes the Samba databases and gateway credentials. Unix account IDs and the files in shared folders remain.

Publish the updated Samba runtime in the release-signed feed before rolling out a system image with the host that gives Core group traversal. Update Samba from that feed as part of the system upgrade so the frontend pulls in the matching runtime. If the newer host applies the new directory layout while an older runtime is still installed, the older Samba manager exits and Samba stays stopped until the runtime is updated. The updated runtime also accepts the previous host's layout, so you can update Samba before the system.

The OneKVM release signature authorizes the runtime's systemd, sysusers and
tmpfiles contents. The host verifies the file paths, modes, digests, and
script-free package structure. It accepts only the declared Samba group and
two private directory rules. The release review covers systemd unit directives.

The smbd service writes startup and client activity to one file at
`/run/onekvm/samba/log/log.smbd`. The service's `--log-basename` takes
precedence over the per-client `log file` setting in smb.conf. Samba's
`max log size = 1024` still applies and rotates that file to `log.smbd.old`.
The logs are cleared on reboot.

For a legacy scripted runtime, run
`opkg remove onekvm-extension-samba onekvm-samba-runtime` as root, then install
Samba again. This runs the old package's removal scripts once.


Build with `make` and run the native tests with `make test`. OpenEmbedded recipes in `onekvm-distro` are the supported way to package the runtime and extension for NanoKVM images.
