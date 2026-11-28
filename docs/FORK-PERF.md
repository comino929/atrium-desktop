# 本分支：低占用 + 录屏 / UU 远程兼容

两项默认写在进程入口 `native/core/main.cpp`，只在 `settings.json` 里**没有**对应键时生效
（全新安装，或从上游带过来、从未保存过设置的文件）：

1. **`remoteVisible` 缺省 ⇒ 开。** Atrium 不创建任何屏幕采集（Desktop Duplication、
   Windows.Graphics.Capture、小组件的桌面抓取都不跑），玻璃直接映壁纸；同时所有
   Atrium 窗口 `WDA_NONE`——桌面复制类录屏与远控（UU 远程、ToDesk、向日葵、
   OBS / Win+G）都能看到玻璃栏。
2. **`widgetBackdrop` 缺省 ⇒ `wallpaper`。** 小组件只读壁纸文件，不再建立桌面抓取会话。

## 为什么默认值写在 main.cpp，而不是 settings.h

`tests/SettingsChecks` 把两处旧默认写进了断言（`new BarSettings()` 必须是
`remoteVisible = false`、`widgetBackdrop = desktop`），而这份契约是 C++ / C# /
schema / 测试四路对齐的；直接改默认要同时改四处并调整测试。把 fork 默认放在启动入口，
键集合、schema 与 C# 模型全保持上游原样，后续 merge 上游的冲突最小。

## 代价与开关

- 玻璃不再实时折射桌面，只映壁纸；悬停放大、面板开合等动画照旧。
- 想要实时折射：设置中心把“远程可见 / 远程控制兼容”关掉即可（立即生效），
  代价是桌面复制类录屏和 UU 远控会重新看不到 Atrium。

## 已有安装（settings.json 已写入 false）

设置文件只要保存过一次就会带上全部键，缺省逻辑不再生效。二选一：

- 退出 Atrium，运行 `tools/fork-low-footprint.ps1`（先备份 `settings.json.bak`；
  `-Off` 可还原）；或
- 在设置中心打开“远程可见”，把小组件背景改成“壁纸”，保存后重启 Atrium。

## 验证

- 启动日志：`core: fork default: remote-visible glass, no screen capture`，
  `core: fork default: wallpaper widget glass, no desktop capture`。
- 渲染日志：`render: remote-control mode, the glass shows the wallpaper`。
- Win+G / OBS 预览、UU 远程画面里能看到玻璃栏。
- 任务管理器：Atrium.exe 的 GPU 引擎与 CPU 占用应明显下降；
  日志每分钟一行 `render: last minute … MB` 可对比私有内存。

## 未做

- 不检测进程（不会在 UU / OBS 启动时自动切换），默认常开、手动关。

## 构建

`tools/build.ps1 -Zip -Tests`（MSVC + .NET 10 SDK + Windows SDK + CMake 3.25）；
或在 fork 的 Actions 里启用 `build` 后 push / PR 产出 `Atrium-*-win-x64.zip`。
