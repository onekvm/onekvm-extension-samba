# OneKVM Samba 扩展

这个扩展在高级设置中提供三组功能：

- 将指定的用户数据目录通过 SMB 共享；
- 管理 Samba 用户；
- 挂载远程 SMB 共享作为 Gateway，并可选地接入虚拟媒体。

网页扩展本身不持有特权。插件 CLI 会把经过验证的 JSON 通过 `/run/onekvm/samba/control.sock` 发送给最小化的特权服务 `onekvm-samba-manager`；临时目录允许扩展组穿越，而控制 socket 本身仅允许 root 和该组写入。只有该服务负责账号变更、`smbd` 和 CIFS 挂载。密码参数在 manifest 中标记为 `secret`，扩展宿主只从 stdin 传递，不会写入进程参数。

集成共享不能删除，但可以禁用或设置为只读。用户添加的共享必须是 `/mnt/storage` 下已经存在的目录，UI 和 runtime 都会校验。

远程 Gateway 固定挂载到 `/data/onekvm/app-data/samba/gateways`。只有当 Gateway 已启用、挂载成功并勾选“用于虚拟媒体”时，runtime 才会在 `directories-output.json` 中动态发布 `kind: "virtual-media"`、`location: "data"` 的只读路径。

安装插件时会通过软件包依赖一并安装 `cifs-utils` 和目标机型的 `onekvm-kernel-module-cifs`，后者包含 CIFS 所需的辅助模块。扩展宿主在启用插件前加载 `cifs`，无需默认把模块装入系统镜像。目标内核需要启用 `CONFIG_CIFS`；能力缺失时配置仍会保存，UI 会显示原因，但不会发布虚拟媒体路径。

从 OneKVM 正式发布密钥签名的软件源安装 Samba。宿主会先创建系统组和私有目录，再启动管理服务。卸载会删除 Samba 数据库和网关凭据，保留 Unix 账号 ID 和共享目录中的文件。

发布包含新版宿主的系统镜像前，先把支持新目录权限布局的 Samba 运行时发布到正式签名软件源。更新系统时也从该源更新 Samba，由前端安装配套运行时。新版宿主应用新布局后，仍在使用的旧版 Samba manager 会退出，Samba 将停止到运行时更新为止。新版运行时也接受旧宿主布局，因此可以先更新 Samba，再更新系统。

OneKVM 的正式发布签名授权运行时的 systemd、sysusers 和 tmpfiles 内容。宿主核对文件的路径、权限和摘要，拒绝携带维护脚本的软件包，并仅允许声明 Samba 组和两个私有目录。systemd 单元指令由发布流程审查。

smbd 把启动和客户端活动写入同一个文件 `/run/onekvm/samba/log/log.smbd`。
服务的 `--log-basename` 优先于 smb.conf 按客户端分文件的 `log file` 设置。
`max log size = 1024` 仍然生效，Samba 会把超限的日志轮转为 `log.smbd.old`。
重启会清除这些日志。

如果设备装有带脚本的旧运行时，以 root 执行
`opkg remove onekvm-extension-samba onekvm-samba-runtime`，再安装 Samba。此操作会执行一次旧包的卸载脚本。


本机可运行 `make` 做基础编译，用 `make test` 运行原生测试。NanoKVM 的 runtime 和扩展软件包必须通过 `onekvm-distro` 的 OpenEmbedded recipe 构建。
