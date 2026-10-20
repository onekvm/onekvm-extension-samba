(() => {
  const runtime = window.OneKVMPluginUI.v1
  const { computed, defineComponent, h, onBeforeUnmount, onMounted, ref } = runtime.vue
  const {
    NAlert, NButton, NCard, NForm, NFormItem, NInput, NModal, NSpin,
    NSwitch, NTabPane, NTabs, NTag, useDialog, useMessage,
  } = runtime.naive
  const StorageDirectoryPicker = runtime.dialogs.StorageDirectoryPicker
  const t = runtime.i18n.createMessages({
    default: {
      description: 'Share user data over SMB and connect remote Samba shares as gateways.',
      service: 'Samba server', running: 'Running', stopped: 'Stopped', unavailable: 'Not ready',
      serviceHint: 'The server starts when it is enabled and has at least one user and one active share.',
      workgroup: 'Workgroup', save: 'Save', refresh: 'Refresh',
      shares: 'Shares', users: 'Users', gateways: 'Gateway', addShare: 'Add share',
      integrated: 'Integrated', enabled: 'Enabled', readOnly: 'Read only', readWrite: 'Read/write',
      noShares: 'No shares configured.', shareName: 'Share name', folder: 'Folder', chooseFolder: 'Choose folder…',
      storageOnly: 'Custom shares can only use folders under /mnt/storage.', add: 'Add', cancel: 'Cancel', delete: 'Delete',
      addUser: 'Add user', username: 'Username', password: 'Password', changePassword: 'Change password',
      passwordHint: 'Use 8–128 characters.', noUsers: 'No Samba users. Add a user before starting the server.',
      addGateway: 'Add gateway', edit: 'Edit', remote: 'Remote share', remoteHint: 'Use //server/share format.',
      domain: 'Domain (optional)', useVirtualMedia: 'Use for virtual media', mounted: 'Mounted', notMounted: 'Not mounted',
      gatewayUnavailable: 'This system image does not include CIFS support. Gateway settings can be saved, but remote shares cannot be mounted yet.',
      gatewayVirtualHint: 'Mounted gateways marked for virtual media are published dynamically as read-only virtual-media paths.',
      noGateways: 'No remote Samba gateways configured.', mountPath: 'Mount path',
      confirmDeleteShare: 'Delete this custom share?', confirmDeleteUser: 'Delete this Samba user?',
      confirmDeleteGateway: 'Delete this gateway and unmount it?', saved: 'Saved.', created: 'Created.', deleted: 'Deleted.',
      selectFolder: 'Select a folder', select: 'Select', currentFolder: 'Current folder',
      loadingFolders: 'Loading folders…', emptyFolder: 'This folder has no subfolders.',
      newFolder: 'New folder', folderName: 'Folder name', createFolder: 'Create',
      folderCreated: 'Folder created.', invalidFolderName: 'Enter a valid folder name.', error: 'Operation failed',
    },
    zh: {
      description: '通过 SMB 共享用户数据，并将远程 Samba 共享连接为 Gateway。',
      service: 'Samba 服务器', running: '运行中', stopped: '已停止', unavailable: '未就绪',
      serviceHint: '启用服务后，还需要至少一个 Samba 用户和一个已启用共享，服务器才会运行。',
      workgroup: '工作组', save: '保存', refresh: '刷新',
      shares: '共享', users: '用户', gateways: 'Gateway', addShare: '添加共享',
      integrated: '集成', enabled: '启用', readOnly: '只读', readWrite: '读写',
      noShares: '还没有共享。', shareName: '共享名称', folder: '文件夹', chooseFolder: '选择文件夹…',
      storageOnly: '用户添加的共享只能选择 /mnt/storage 下的文件夹。', add: '添加', cancel: '取消', delete: '删除',
      addUser: '添加用户', username: '用户名', password: '密码', changePassword: '修改密码',
      passwordHint: '请输入 8–128 个字符。', noUsers: '还没有 Samba 用户。请先添加用户再启动服务。',
      addGateway: '添加 Gateway', edit: '编辑', remote: '远程共享', remoteHint: '格式为 //server/share。',
      domain: '域（可选）', useVirtualMedia: '用于虚拟媒体', mounted: '已挂载', notMounted: '未挂载',
      gatewayUnavailable: '当前系统镜像没有 CIFS 支持。可以保存 Gateway 配置，但暂时无法挂载远程共享。',
      gatewayVirtualHint: '挂载成功且勾选“用于虚拟媒体”的 Gateway，会动态发布为只读 virtual-media 路径。',
      noGateways: '还没有远程 Samba Gateway。', mountPath: '挂载路径',
      confirmDeleteShare: '删除这个自定义共享？', confirmDeleteUser: '删除这个 Samba 用户？',
      confirmDeleteGateway: '删除这个 Gateway 并取消挂载？', saved: '已保存。', created: '已创建。', deleted: '已删除。',
      selectFolder: '选择文件夹', select: '选择', currentFolder: '当前文件夹',
      loadingFolders: '正在加载文件夹…', emptyFolder: '此文件夹中没有子文件夹。',
      newFolder: '新建文件夹', folderName: '文件夹名称', createFolder: '创建',
      folderCreated: '文件夹已创建。', invalidFolderName: '请输入有效的文件夹名称。', error: '操作失败',
    },
    'zh-TW': {
      description: '透過 SMB 分享使用者資料，並將遠端 Samba 分享連接為 Gateway。',
      service: 'Samba 伺服器', running: '執行中', stopped: '已停止', unavailable: '未就緒',
      serviceHint: '啟用服務後，還需要至少一個 Samba 使用者和一個已啟用分享，伺服器才會執行。',
      workgroup: '工作群組', save: '儲存', refresh: '重新整理',
      shares: '分享', users: '使用者', gateways: 'Gateway', addShare: '新增分享',
      integrated: '整合', enabled: '啟用', readOnly: '唯讀', readWrite: '讀寫',
      noShares: '尚未設定分享。', shareName: '分享名稱', folder: '資料夾', chooseFolder: '選擇資料夾…',
      storageOnly: '使用者新增的分享只能選擇 /mnt/storage 下的資料夾。', add: '新增', cancel: '取消', delete: '刪除',
      addUser: '新增使用者', username: '使用者名稱', password: '密碼', changePassword: '變更密碼',
      passwordHint: '請輸入 8–128 個字元。', noUsers: '尚無 Samba 使用者。請先新增使用者再啟動服務。',
      addGateway: '新增 Gateway', edit: '編輯', remote: '遠端分享', remoteHint: '格式為 //server/share。',
      domain: '網域（選填）', useVirtualMedia: '用於虛擬媒體', mounted: '已掛載', notMounted: '未掛載',
      gatewayUnavailable: '目前系統映像沒有 CIFS 支援。可以儲存 Gateway 設定，但暫時無法掛載遠端分享。',
      gatewayVirtualHint: '掛載成功且勾選「用於虛擬媒體」的 Gateway，會動態發佈為唯讀 virtual-media 路徑。',
      noGateways: '尚無遠端 Samba Gateway。', mountPath: '掛載路徑',
      confirmDeleteShare: '刪除這個自訂分享？', confirmDeleteUser: '刪除這個 Samba 使用者？',
      confirmDeleteGateway: '刪除這個 Gateway 並取消掛載？', saved: '已儲存。', created: '已建立。', deleted: '已刪除。',
      selectFolder: '選擇資料夾', select: '選擇', currentFolder: '目前資料夾',
      loadingFolders: '正在載入資料夾…', emptyFolder: '此資料夾中沒有子資料夾。',
      newFolder: '新增資料夾', folderName: '資料夾名稱', createFolder: '建立',
      folderCreated: '資料夾已建立。', invalidFolderName: '請輸入有效的資料夾名稱。', error: '操作失敗',
    },
  })

  const Page = defineComponent({
    name: 'SambaPage',
    props: { host: { type: Object, required: true } },
    setup(props) {
      const status = ref(null)
      const loading = ref(false)
      const busy = ref('')
      const error = ref('')
      const workgroup = ref('WORKGROUP')
      const shareOpen = ref(false)
      const folderPickerOpen = ref(false)
      const shareForm = ref({ name: '', path: '/mnt/storage', read_only: false })
      const userOpen = ref(false)
      const passwordOpen = ref(false)
      const userForm = ref({ username: '', password: '' })
      const passwordUser = ref('')
      const gatewayOpen = ref(false)
      const gatewayPasswordOpen = ref(false)
      const gatewayForm = ref({ id: '', name: '', remote: '', username: '', password: '', domain: '', enabled: true, read_only: true, virtual_media: false })
      const passwordGateway = ref('')
      const message = useMessage()
      const dialog = useDialog()
      let timer = null

      const shares = computed(() => status.value?.shares || [])
      const users = computed(() => status.value?.users || [])
      const gateways = computed(() => status.value?.gateways || [])
      const workgroupValid = computed(() => /^[A-Za-z0-9_-]{1,15}$/.test(workgroup.value))
      const shareValid = computed(() => Boolean(shareForm.value.name.trim()) && /^\/mnt\/storage(?:\/|$)/.test(shareForm.value.path))
      const userValid = computed(() => /^[a-z][a-z0-9_.-]{0,30}$/.test(userForm.value.username) && userForm.value.password.length >= 8 && userForm.value.password.length <= 128)
      const passwordValid = computed(() => userForm.value.password.length >= 8 && userForm.value.password.length <= 128)
      const gatewayValid = computed(() => Boolean(gatewayForm.value.name.trim()) && /^\/\/[^/]+\/[^/]+$/.test(gatewayForm.value.remote) && Boolean(gatewayForm.value.username) && (gatewayForm.value.id || gatewayForm.value.password.length > 0))

      function setStatus(next) {
        status.value = next
        if (document.activeElement?.getAttribute('data-samba-workgroup') !== 'true') workgroup.value = next.workgroup || 'WORKGROUP'
      }

      async function refresh(showSpinner = false) {
        if (loading.value) return
        loading.value = true
        if (showSpinner) busy.value = 'refresh'
        try {
          setStatus(await props.host.invoke('status'))
          error.value = ''
        } catch (reason) {
          error.value = reason instanceof Error ? reason.message : String(reason)
        } finally {
          loading.value = false
          if (busy.value === 'refresh') busy.value = ''
        }
      }

      async function invoke(name, payload, success) {
        if (busy.value) return false
        busy.value = name
        error.value = ''
        try {
          setStatus(await props.host.invoke(name, payload))
          if (success) message.success(success)
          return true
        } catch (reason) {
          error.value = reason instanceof Error ? reason.message : String(reason)
          return false
        } finally {
          busy.value = ''
        }
      }

      function confirm(content, action) {
        dialog.warning({ title: t.delete, content, positiveText: t.delete, negativeText: t.cancel, onPositiveClick: action })
      }

      function openShare() {
        shareForm.value = { name: '', path: '/mnt/storage', read_only: false }
        shareOpen.value = true
      }
      async function addShare() {
        if (!shareValid.value) return
        if (await invoke('share_add', shareForm.value, t.created)) shareOpen.value = false
      }
      function selectFolder(path) {
        shareForm.value.path = path
      }

      function openUser() {
        userForm.value = { username: '', password: '' }
        userOpen.value = true
      }
      function openUserPassword(username) {
        passwordUser.value = username
        userForm.value = { username, password: '' }
        passwordOpen.value = true
      }
      async function addUser() {
        if (!userValid.value) return
        if (await invoke('user_add', userForm.value, t.created)) userOpen.value = false
      }
      async function updateUserPassword() {
        if (!passwordValid.value) return
        if (await invoke('user_password', userForm.value, t.saved)) passwordOpen.value = false
      }

      function blankGateway() {
        return { id: '', name: '', remote: '', username: '', password: '', domain: '', enabled: true, read_only: true, virtual_media: false }
      }
      function openGateway(gateway = null) {
        gatewayForm.value = gateway ? {
          id: gateway.id, name: gateway.name, remote: gateway.remote, username: gateway.username,
          password: '', domain: gateway.domain || '', enabled: gateway.enabled,
          read_only: gateway.read_only, virtual_media: gateway.virtual_media,
        } : blankGateway()
        gatewayOpen.value = true
      }
      async function saveGateway() {
        if (!gatewayValid.value) return
        const form = { ...gatewayForm.value }
        const method = form.id ? 'gateway_update' : 'gateway_add'
        if (form.id) delete form.password
        else delete form.id
        if (await invoke(method, form, form.id ? t.saved : t.created)) gatewayOpen.value = false
      }
      function openGatewayPassword(gateway) {
        passwordGateway.value = gateway.id
        gatewayForm.value.password = ''
        gatewayPasswordOpen.value = true
      }
      async function updateGatewayPassword() {
        const password = gatewayForm.value.password
        if (!password) return
        if (await invoke('gateway_password', { id: passwordGateway.value, password }, t.saved)) gatewayPasswordOpen.value = false
      }

      onMounted(() => {
        void refresh(true)
        timer = window.setInterval(() => { void refresh(false) }, 5000)
      })
      onBeforeUnmount(() => { if (timer !== null) window.clearInterval(timer) })

      const switchControl = (value, loading, update) => h(NSwitch, { value, loading, disabled: Boolean(busy.value), 'onUpdate:value': update })
      const row = (main, meta, controls, extra = null) => h('div', { class: 'smb-row' }, [
        h('div', { class: 'smb-row-copy' }, [h('strong', main), meta ? h('code', meta) : null, extra]),
        h('div', { class: 'smb-row-controls' }, controls),
      ])
      const formSwitch = (label, key) => h('label', { class: 'smb-form-switch' }, [h('span', label), h(NSwitch, { value: gatewayForm.value[key], 'onUpdate:value': (value) => { gatewayForm.value[key] = value } })])
      const modalActions = (valid, submit) => h('div', { class: 'smb-modal-actions' }, [
        h(NButton, { onClick: () => { shareOpen.value = false; userOpen.value = false; passwordOpen.value = false; gatewayOpen.value = false; gatewayPasswordOpen.value = false } }, { default: () => t.cancel }),
        h(NButton, { type: 'primary', loading: Boolean(busy.value), disabled: !valid || Boolean(busy.value), onClick: submit }, { default: () => t.save }),
      ])

      return () => h('section', { class: 'smb-page' }, [
        h('header', { class: 'smb-heading' }, [
          h('div', [h('h2', 'Samba'), h('p', t.description)]),
          h(NButton, { secondary: true, loading: busy.value === 'refresh', disabled: Boolean(busy.value && busy.value !== 'refresh'), onClick: () => refresh(true) }, { default: () => t.refresh }),
        ]),
        error.value ? h(NAlert, { type: 'error', bordered: false }, { default: () => error.value }) : null,
        h(NCard, { class: 'smb-service-card', bordered: true }, { default: () => [
          h('div', { class: 'smb-service-main' }, [
            h('div', { class: 'smb-service-copy' }, [
              h('span', { class: ['smb-status-dot', status.value?.running ? 'is-running' : ''] }),
              h('div', [h('strong', t.service), h('small', t.serviceHint)]),
            ]),
            h('div', { class: 'smb-service-control' }, [
              h(NTag, { type: status.value?.running ? 'success' : 'default', bordered: false }, { default: () => status.value?.running ? t.running : t.stopped }),
              switchControl(Boolean(status.value?.service_enabled), busy.value === 'service_set', (enabled) => invoke('service_set', { enabled }, t.saved)),
            ]),
          ]),
          h('div', { class: 'smb-workgroup' }, [
            h('label', [h('span', t.workgroup), h(NInput, { value: workgroup.value, maxlength: 15, disabled: Boolean(busy.value), 'data-samba-workgroup': 'true', 'onUpdate:value': (value) => { workgroup.value = value } })]),
            h(NButton, { secondary: true, loading: busy.value === 'workgroup_set', disabled: !workgroupValid.value || workgroup.value === status.value?.workgroup || Boolean(busy.value), onClick: () => invoke('workgroup_set', { workgroup: workgroup.value }, t.saved) }, { default: () => t.save }),
          ]),
        ] }),
        h(NSpin, { show: !status.value && loading.value }, { default: () => h(NTabs, { type: 'line', animated: true }, {
          default: () => [
            h(NTabPane, { name: 'shares', tab: `${t.shares} · ${shares.value.length}` }, { default: () => h('section', { class: 'smb-section' }, [
              h('div', { class: 'smb-section-lead' }, [h('p', t.storageOnly), h(NButton, { type: 'primary', onClick: openShare }, { default: () => t.addShare })]),
              shares.value.length ? h('div', { class: 'smb-list' }, shares.value.map((share) => row(
                share.name,
                share.path,
                [
                  share.builtin ? h(NTag, { size: 'small', bordered: false }, { default: () => t.integrated }) : null,
                  h('label', { class: 'smb-inline-control' }, [h('span', t.readOnly), switchControl(share.read_only, busy.value === 'share_update', (read_only) => invoke('share_update', { id: share.id, enabled: share.enabled, read_only }, t.saved))]),
                  h('label', { class: 'smb-inline-control' }, [h('span', t.enabled), switchControl(share.enabled, busy.value === 'share_update', (enabled) => invoke('share_update', { id: share.id, enabled, read_only: share.read_only }, t.saved))]),
                  !share.builtin ? h(NButton, { quaternary: true, type: 'error', disabled: Boolean(busy.value), onClick: () => confirm(t.confirmDeleteShare, () => invoke('share_delete', { id: share.id }, t.deleted)) }, { default: () => t.delete }) : null,
                ],
              ))) : h('div', { class: 'smb-empty' }, t.noShares),
            ]) }),
            h(NTabPane, { name: 'users', tab: `${t.users} · ${users.value.length}` }, { default: () => h('section', { class: 'smb-section' }, [
              h('div', { class: 'smb-section-lead' }, [h('p', t.noUsers), h(NButton, { type: 'primary', onClick: openUser }, { default: () => t.addUser })]),
              users.value.length ? h('div', { class: 'smb-list' }, users.value.map((username) => row(username, '', [
                h(NButton, { secondary: true, onClick: () => openUserPassword(username) }, { default: () => t.changePassword }),
                h(NButton, { quaternary: true, type: 'error', onClick: () => confirm(t.confirmDeleteUser, () => invoke('user_delete', { username }, t.deleted)) }, { default: () => t.delete }),
              ]))) : h('div', { class: 'smb-empty' }, t.noUsers),
            ]) }),
            h(NTabPane, { name: 'gateway', tab: `${t.gateways} · ${gateways.value.length}` }, { default: () => h('section', { class: 'smb-section' }, [
              status.value && !status.value.gateway_available ? h(NAlert, { type: 'warning', bordered: false }, { default: () => t.gatewayUnavailable }) : null,
              h('div', { class: 'smb-section-lead' }, [h('p', t.gatewayVirtualHint), h(NButton, { type: 'primary', onClick: () => openGateway() }, { default: () => t.addGateway })]),
              gateways.value.length ? h('div', { class: 'smb-list' }, gateways.value.map((gateway) => row(
                gateway.name,
                gateway.remote,
                [
                  h(NTag, { size: 'small', type: gateway.mounted ? 'success' : gateway.error ? 'error' : 'default', bordered: false }, { default: () => gateway.mounted ? t.mounted : t.notMounted }),
                  gateway.virtual_media ? h(NTag, { size: 'small', bordered: false }, { default: () => t.useVirtualMedia }) : null,
                  h(NButton, { secondary: true, onClick: () => openGateway(gateway) }, { default: () => t.edit }),
                  h(NButton, { secondary: true, onClick: () => openGatewayPassword(gateway) }, { default: () => t.changePassword }),
                  h(NButton, { quaternary: true, type: 'error', onClick: () => confirm(t.confirmDeleteGateway, () => invoke('gateway_delete', { id: gateway.id }, t.deleted)) }, { default: () => t.delete }),
                ],
                gateway.error ? h('small', { class: 'smb-row-error' }, gateway.error) : gateway.mount_path ? h('small', `${t.mountPath}: ${gateway.mount_path}`) : null,
              ))) : h('div', { class: 'smb-empty' }, t.noGateways),
            ]) }),
          ],
        }) }),

        h(NModal, { show: shareOpen.value, preset: 'card', title: t.addShare, class: 'smb-modal', 'onUpdate:show': (value) => { shareOpen.value = value } }, {
          default: () => h(NForm, { labelPlacement: 'top' }, { default: () => [
            h(NFormItem, { label: t.shareName }, { default: () => h(NInput, { value: shareForm.value.name, maxlength: 64, 'onUpdate:value': (value) => { shareForm.value.name = value } }) }),
            h(NFormItem, { label: t.folder }, { default: () => h('div', { class: 'smb-path-input' }, [h('code', shareForm.value.path), h(NButton, { secondary: true, onClick: () => { folderPickerOpen.value = true } }, { default: () => t.chooseFolder })]) }),
            h('label', { class: 'smb-form-switch' }, [h('span', t.readOnly), h(NSwitch, { value: shareForm.value.read_only, 'onUpdate:value': (value) => { shareForm.value.read_only = value } })]),
          ] }),
          footer: () => modalActions(shareValid.value, addShare),
        }),
        h(StorageDirectoryPicker, {
          show: folderPickerOpen.value,
          title: t.selectFolder,
          confirmText: t.select,
          cancelText: t.cancel,
          currentFolderLabel: t.currentFolder,
          refreshLabel: t.refresh,
          loadingText: t.loadingFolders,
          emptyText: t.emptyFolder,
          newFolderText: t.newFolder,
          folderNameText: t.folderName,
          createFolderText: t.createFolder,
          folderCreatedText: t.folderCreated,
          invalidFolderNameText: t.invalidFolderName,
          initialPath: shareForm.value.path,
          'onUpdate:show': (value) => { folderPickerOpen.value = value },
          onSelect: selectFolder,
        }),

        h(NModal, { show: userOpen.value, preset: 'card', title: t.addUser, class: 'smb-modal', 'onUpdate:show': (value) => { userOpen.value = value } }, {
          default: () => h(NForm, { labelPlacement: 'top' }, { default: () => [
            h(NFormItem, { label: t.username }, { default: () => h(NInput, { value: userForm.value.username, maxlength: 31, 'onUpdate:value': (value) => { userForm.value.username = value.toLowerCase() } }) }),
            h(NFormItem, { label: t.password, feedback: t.passwordHint }, { default: () => h(NInput, { value: userForm.value.password, type: 'password', showPasswordOn: 'click', maxlength: 128, 'onUpdate:value': (value) => { userForm.value.password = value } }) }),
          ] }), footer: () => modalActions(userValid.value, addUser),
        }),
        h(NModal, { show: passwordOpen.value, preset: 'card', title: `${t.changePassword} · ${passwordUser.value}`, class: 'smb-modal', 'onUpdate:show': (value) => { passwordOpen.value = value } }, {
          default: () => h(NFormItem, { label: t.password, feedback: t.passwordHint }, { default: () => h(NInput, { value: userForm.value.password, type: 'password', showPasswordOn: 'click', maxlength: 128, 'onUpdate:value': (value) => { userForm.value.password = value } }) }),
          footer: () => modalActions(passwordValid.value, updateUserPassword),
        }),

        h(NModal, { show: gatewayOpen.value, preset: 'card', title: gatewayForm.value.id ? t.edit : t.addGateway, class: 'smb-modal smb-gateway-modal', 'onUpdate:show': (value) => { gatewayOpen.value = value } }, {
          default: () => h(NForm, { labelPlacement: 'top' }, { default: () => [
            h('div', { class: 'smb-form-grid' }, [
              h(NFormItem, { label: t.shareName }, { default: () => h(NInput, { value: gatewayForm.value.name, maxlength: 64, 'onUpdate:value': (value) => { gatewayForm.value.name = value } }) }),
              h(NFormItem, { label: t.remote, feedback: t.remoteHint }, { default: () => h(NInput, { value: gatewayForm.value.remote, placeholder: '//server/share', maxlength: 512, 'onUpdate:value': (value) => { gatewayForm.value.remote = value } }) }),
              h(NFormItem, { label: t.username }, { default: () => h(NInput, { value: gatewayForm.value.username, maxlength: 256, 'onUpdate:value': (value) => { gatewayForm.value.username = value } }) }),
              h(NFormItem, { label: t.domain }, { default: () => h(NInput, { value: gatewayForm.value.domain, maxlength: 256, 'onUpdate:value': (value) => { gatewayForm.value.domain = value } }) }),
              !gatewayForm.value.id ? h(NFormItem, { label: t.password }, { default: () => h(NInput, { value: gatewayForm.value.password, type: 'password', showPasswordOn: 'click', maxlength: 256, 'onUpdate:value': (value) => { gatewayForm.value.password = value } }) }) : null,
            ]),
            h('div', { class: 'smb-form-switches' }, [formSwitch(t.enabled, 'enabled'), formSwitch(t.readOnly, 'read_only'), formSwitch(t.useVirtualMedia, 'virtual_media')]),
          ] }), footer: () => modalActions(gatewayValid.value, saveGateway),
        }),
        h(NModal, { show: gatewayPasswordOpen.value, preset: 'card', title: t.changePassword, class: 'smb-modal', 'onUpdate:show': (value) => { gatewayPasswordOpen.value = value } }, {
          default: () => h(NFormItem, { label: t.password }, { default: () => h(NInput, { value: gatewayForm.value.password, type: 'password', showPasswordOn: 'click', maxlength: 256, 'onUpdate:value': (value) => { gatewayForm.value.password = value } }) }),
          footer: () => modalActions(Boolean(gatewayForm.value.password), updateGatewayPassword),
        }),
      ])
    },
  })

  runtime.register('samba', {
    apiVersion: 1,
    component: Page,
    styles: [`
      .smb-page { display: grid; gap: 16px; }
      .smb-heading { display: flex; align-items: flex-start; justify-content: space-between; gap: 12px; }
      .smb-heading h2 { margin: 0; color: var(--foreground); font-size: 22px; font-weight: 650; letter-spacing: -.02em; }
      .smb-heading p { max-width: 680px; margin: 5px 0 0; color: var(--muted-foreground); line-height: 1.5; }
      .smb-service-card { background: var(--card); }
      .smb-service-main { display: flex; align-items: center; justify-content: space-between; gap: 16px; }
      .smb-service-copy { display: flex; align-items: center; gap: 12px; }
      .smb-service-copy > div { display: grid; gap: 4px; }
      .smb-service-copy strong { color: var(--foreground); font-size: 16px; }
      .smb-service-copy small { color: var(--muted-foreground); line-height: 1.45; }
      .smb-status-dot { width: 10px; height: 10px; flex: 0 0 auto; border-radius: 50%; background: var(--muted-foreground); box-shadow: 0 0 0 4px var(--muted); }
      .smb-status-dot.is-running { background: var(--success); box-shadow: 0 0 0 4px color-mix(in srgb, var(--success) 16%, transparent); }
      .smb-service-control, .smb-row-controls, .smb-inline-control, .smb-form-switch { display: flex; align-items: center; gap: 8px; }
      .smb-workgroup { display: grid; grid-template-columns: minmax(180px, 280px) auto; align-items: end; gap: 8px; margin-top: 16px; padding-top: 14px; border-top: 1px solid var(--border); }
      .smb-workgroup label { display: grid; gap: 6px; color: var(--muted-foreground); font-size: 12px; font-weight: 500; }
      .smb-section { display: grid; gap: 12px; padding-top: 4px; }
      .smb-section-lead { display: flex; align-items: center; justify-content: space-between; gap: 12px; }
      .smb-section-lead p { margin: 0; color: var(--muted-foreground); line-height: 1.45; }
      .smb-list { overflow: hidden; border: 1px solid var(--border); border-radius: var(--radius-large); background: var(--card); }
      .smb-row { display: flex; min-height: 66px; align-items: center; justify-content: space-between; gap: 16px; padding: 10px 12px; border-bottom: 1px solid var(--border); }
      .smb-row:last-child { border-bottom: 0; }
      .smb-row-copy { display: grid; min-width: 0; gap: 4px; }
      .smb-row-copy strong { color: var(--foreground); font-size: 14px; font-weight: 600; }
      .smb-row-copy code { overflow: hidden; color: var(--muted-foreground); font-family: var(--onekvm-font-mono); font-size: 12px; text-overflow: ellipsis; white-space: nowrap; }
      .smb-row-copy small { color: var(--muted-foreground); }
      .smb-row-error { color: var(--destructive) !important; }
      .smb-row-controls { flex: 0 0 auto; flex-wrap: wrap; justify-content: flex-end; }
      .smb-inline-control { color: var(--muted-foreground); font-size: 12px; }
      .smb-empty { padding: 36px 16px; border: 1px dashed var(--border); border-radius: var(--radius-large); color: var(--muted-foreground); text-align: center; }
      .smb-modal { width: min(500px, calc(100vw - 28px)); }
      .smb-gateway-modal { width: min(680px, calc(100vw - 28px)); }
      .smb-modal-actions { display: flex; justify-content: flex-end; gap: 8px; }
      .smb-path-input { display: flex; width: 100%; align-items: center; gap: 8px; }
      .smb-path-input code { min-width: 0; flex: 1; overflow: hidden; padding: 8px 10px; border: 1px solid var(--border); border-radius: var(--radius); background: var(--muted); color: var(--foreground); font-family: var(--onekvm-font-mono); text-overflow: ellipsis; white-space: nowrap; }
      .smb-form-grid { display: grid; grid-template-columns: repeat(2, minmax(0, 1fr)); gap: 0 14px; }
      .smb-form-switches { display: flex; flex-wrap: wrap; gap: 18px; }
      .smb-form-switch { justify-content: space-between; color: var(--foreground); font-size: 13px; }
      @media (max-width: 700px) {
        .smb-service-main, .smb-row, .smb-section-lead { align-items: stretch; flex-direction: column; }
        .smb-service-control, .smb-row-controls { justify-content: space-between; }
        .smb-form-grid { grid-template-columns: 1fr; }
      }
      @media (max-width: 440px) { .smb-workgroup { grid-template-columns: 1fr; } }
    `],
  })
})()
