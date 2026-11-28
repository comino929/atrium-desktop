# 本分支的低占用与录屏兼容

这个 fork 把两件事做成了默认，而不是选项：

1. **录屏、UU 远程（以及 ToDesk、向日葵等基于 DXGI 桌面复制的远控）能看到 Atrium。**
   `remoteVisible` 默认打开：Atrium 的窗口不再从任何采集里排除（WDA_NONE），
   玻璃改映桌面壁纸，因此不读屏，也不会在别人的采集里“看不见”。
2. **不跑屏幕采集，资源占用最低。** 打开上面这一项时，进程不创建
   Desktop Duplication / Windows.Graphics.Capture 会话，没有每帧的全屏拷贝
   和 60 Hz 的空转轮询；小组件的 `widgetBackdrop` 也默认 `wallpaper`，
   不再启动桌面窗口抓取。玻璃在壁纸不变时复用上一帧，边缘的单次采样
   取代了原本的红绿蓝三次色散采样。

## 代价与开关

- 玻璃不再折射实时桌面，只映壁纸；悬停放大、面板开合等动画照旧。
- 想要实时折射：设置中心 › 系统 › “远程控制兼容”关掉即可（立即生效），
  代价是用桌面复制采集的录屏和远控会重新看不到 Atrium。
- 想只省电、不要兼容：保留本分支的 `widgetBackdrop=wallpaper`，
  并关掉“远程控制兼容”，此时空闲采集轮询已从 60 Hz 降到约 30 Hz。

## 验证

- `tools/build.ps1 -Zip -Tests` 全量构建；或在本 fork 的 Actions 里启用
  `build` 后 push/PR 自动产出 `Atrium-*-win-x64.zip`。
- 运行时日志每分钟一行 `render: last minute … private … MB`，
  可直接对比私有内存与 work/present 耗时。
