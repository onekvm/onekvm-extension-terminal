# OneKVM 终端扩展

扩展在两个入口提供同一个受 Web 登录会话保护的终端：

- 控制台“小工具”中的浮动“终端”窗口；
- “高级设置”中的“终端”页面。

两个入口都复用 OneKVM UI 提供的 xterm.js，通过 WebSocket 连接 PTY。高级设置
还可以选择新会话使用 `onekvm-extension` 普通用户或 `root`，并配置两个入口共用的
整套终端主题；除预设主题外，也可以自定义界面颜色与完整的 16 色 ANSI 色板。默认
主题为黑底白字。高级设置页的终端预览只会在点击居中的“连接终端”按钮后建立
会话。root PTY 使用系统 `login` 流程并显示 MOTD；普通用户 PTY 因
`onekvm-extension` 是不可登录的服务账号，仍直接启动交互式登录 Shell。两种模式
都会加载 `/etc/profile`。

扩展声明 `host-unrestricted` 权限，以便 PTY 服务创建两种身份的 Shell。选择
root 后，登录会话对整台宿主机拥有不受限制的文件系统、设备、网络、capability、
命名空间与资源访问；非 root 会话仍会降权到 `onekvm-extension` 用户。
