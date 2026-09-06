# OpenEmbedded layer

This layer packages the Samba extension and its privileged service payload.
The integrating distro must set `ONEKVM_COMPONENT_SRCREV`. The layer supports
`wrynose` and depends on the distro-owned `onekvm` layer.
