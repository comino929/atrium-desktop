# 本分支的适配：低占用 + 录屏 / UU 远程兼容

适用核显 / 老机器（例如 i5-4460 + HD 4600）同时又要用录屏、UU 远程的场景。
改动只落在启动入口，`native/core/settings.h`、schema 与 C# 模型仍与上游一致。

## 三项默认（`native/core/main.cpp`）

设置文件里没有对应键时生效（全新安装）：

1. **`remoteVisible` 缺省 ⇒ 开。** Atrium 不创建任何屏幕采集（Desktop Duplication、
   Windows.Graphics.Capture、小组件桌面抓取都不跑），玻璃直接映壁纸；同时所有
   Atrium 窗口 `WDA_NONE`——桌面复制类录屏与远控都能看到玻璃栏。
2. **`widgetBackdrop` 缺省 ⇒ `wallpaper`。** 小组件只读壁纸文件，不再建立桌面抓取会话。
3. **`autoUpdate` 缺省 ⇒ 关。** 上游 release 会整体替换 Atrium.exe，等于把本分支改回原样；
   保持“手动更新”：需要时自己 merge 上游，或改成发布你自己的 release。

**已有安装**：上游保存过设置的文件带全部键，缺省逻辑不会触发。本构建首次启动会做一次
迁移：把上面三项写成低占用值、写回 `settings.json`，并在 `%LOCALAPPDATA%\Atrium\` 留一个
`fork-low-footprint.applied` 标记；之后以设置为准（设置中心里改回来就真的改回来，
不会每次启动又被覆写）。`tools/fork-low-footprint.ps1` 可随时重新套用（`-Off` 还原）。

## 资源省在哪

- **内存**：不再持有全屏桌面纹理与采集帧池（一张 3200×2000 的 BGRA 纹理就是 25 MB 级别）。
- **CPU**：不跑 Desktop Duplication 轮询；空闲时渲染线程睡到下一次事件或下一个整秒。
- **GPU**：不做全屏拷贝、不采桌面；玻璃只采壁纸，DirectComposition 合成照旧（很轻）。
- **采集**：兼容模式下所有 Atrium 窗口 `WDA_NONE`，DDA 排除属性也关掉。

## 兼容矩阵

| 场景 | 结果 |
| --- | --- |
| Win+G / Xbox Game Bar（WGC） | 可见 |
| OBS 显示器采集（DXGI Desktop Duplication） | 可见 |
| OBS 窗口采集（Windows.Graphics.Capture） | 可见 |
| UU 远程（桌面复制） | 可见、可操作 |
| ToDesk / 向日葵 / Parsec | 可见 |
| Windows 远程桌面（RDP） | 玻璃正常渲染（壁纸不依赖 DDA） |
| Chrome 远程桌面 | 可见 |
| 微信 / QQ 截图（GDI / DXGI） | 可见 |

## 取舍

- 玻璃不再实时折射桌面，改映壁纸；动画、悬停放大、面板开合照旧。
- 想要实时折射：设置中心关闭“远程可见 / 远程控制兼容”。此时恢复桌面采集，
  功耗回到上游水平，且桌面复制类采集会重新看不到 Atrium。
- 隐私模式（`notifyHideBody`，隐藏通知正文）与兼容模式互斥：兼容模式会把通知卡片
  一并采集。需要隐私时关闭兼容模式。
- 自动更新关闭。若要跟上游：`git fetch upstream && git merge upstream/main`，
  解冲突后重新构建；直接让上游 release 覆盖安装会丢掉本分支的改动。

## 低配机建议（可选）

- 保持 `remoteVisible = true`、`widgetBackdrop = wallpaper`。
- 时钟只到分钟（`showClockSeconds = false`，默认）。
- 悬停放大 `magnify` 1.2~1.4（默认 1.7）。
- Stage Manager 默认关闭；不用小组件可把 `widgets` 关掉。

## 验证

- 启动日志：`core: fork default: remote-visible glass, no screen capture`，
  `core: fork default: wallpaper widget glass, no desktop capture`，
  `core: fork default: auto-update off`；已有安装还会出现
  `core: fork defaults written to settings.json`。
- 渲染日志：`render: remote-control mode, the glass shows the wallpaper`。
- Win+G / OBS 预览、UU 远程画面里应能看到玻璃栏。
- 任务管理器对比 Atrium.exe 的 CPU / GPU / 内存；日志每分钟一行 `render: last minute … MB`。

## 构建

- 本机：`tools/build.ps1 -Zip -Tests`（MSVC + .NET 10 SDK + Windows SDK + CMake 3.25）。
- 云端：fork 的 Actions 页先点 `Enable workflows`，再 Actions → build → Run workflow →
  选 `perf/low-footprint`；产物是 `Atrium-win-x64`（`dist/*.zip`）。
- 本分支未在 Windows 上实构；设置契约（键集合 / 默认值 / 四路比对）完全未动，
  SettingsChecks 与上游一致，但最终以构建结果为准。

## 未做

- 不检测 UU / OBS 进程自动切换：保持常开、手动关。
