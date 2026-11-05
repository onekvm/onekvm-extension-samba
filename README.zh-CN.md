# OneKVM Samba 扩展

这个扩展在高级设置中提供三组功能：

- 将指定的用户数据目录通过 SMB 共享；
- 管理 Samba 用户；
- 挂载远程 SMB 共享作为 Gateway，并可选地接入虚拟媒体。

网页扩展本身不持有特权。插件 CLI 会把经过验证的 JSON 通过 `/run/onekvm-samba/control.sock` 发送给最小化的特权服务 `onekvm-samba-manager`；临时目录允许扩展组穿越，而控制 socket 本身仅允许 root 和该组写入。只有该服务负责账号变更、`smbd` 和 CIFS 挂载。密码参数在 manifest 中标记为 `secret`，扩展宿主只从 stdin 传递，不会写入进程参数。

集成共享不能删除，但可以禁用或设置为只读。用户添加的共享必须是 `/mnt/storage` 下已经存在的目录，UI 和 runtime 都会校验。

远程 Gateway 固定挂载到 `/data/onekvm/app-data/samba/gateways`。只有当 Gateway 已启用、挂载成功并勾选“用于虚拟媒体”时，runtime 才会在 `directories-output.json` 中动态发布 `kind: "virtual-media"`、`location: "data"` 的只读路径。

安装插件时会通过软件包依赖一并安装 `cifs-utils` 和目标机型的 `onekvm-kernel-module-cifs`，后者包含 CIFS 所需的辅助模块。扩展宿主在启用插件前加载 `cifs`，无需默认把模块装入系统镜像。目标内核需要启用 `CONFIG_CIFS`；能力缺失时配置仍会保存，UI 会显示原因，但不会发布虚拟媒体路径。

在线安装 runtime 时，先使用 `systemd-tmpfiles` 应用 `onekvm-samba.conf`，再启动管理服务，确保 systemd 创建服务挂载命名空间前所有可写目录已经存在。插件要求 runtime 的包版本不低于同次构建的插件包版本；两者一同发布时保持包 revision 同步。

本机可运行 `make` 做基础编译；NanoKVM 的 runtime 和扩展软件包必须通过 `onekvm-distro` 的 OpenEmbedded recipe 构建。
