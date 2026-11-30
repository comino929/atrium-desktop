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

## 按机器自动降档（`native/core/hardware_profile.cpp`）

启动时读 CPU 名称、第一块硬件 GPU（DXGI）、线程数与物理内存，打一行日志：

    core: hardware: Intel(R) Core(TM) i5-4460 CPU @ 3.20GHz | Intel(R) HD Graphics 4600 (integrated) | 4 threads | 15.9 GB

判定为低配（核显，且线程 ≤ 4 或内存 ≤ 8 GB）时，在内存里再降一档，并打一条
`core: low-end profile: …`。降的是这些：

| 键 | 值 | 为什么 |
| --- | --- | --- |
| `remoteVisible` | `true` | 不抓屏，整屏采集与上传全省 |
| `widgetBackdrop` | `wallpaper` | 小组件不建桌面抓取会话 |
| `autoUpdate` | `false` | 自动更新会覆盖 fork |
| `windowPeek` | `false` | 不注册 DWM 缩略图 |
| `genieMinimize` / `stageManager` | `false` | 少一套动画与窗口管理 |
| `blur` / `refraction` / `dispersion` / `highlight` | ≤ 0.40 / 20 px / 0.20 / 0.65 | 玻璃的每像素成本 |
| `magnify` | ≤ 1.5 | 悬停放大的重绘范围 |

只降不升：值本来就更低就保持。`main.cpp` 的一次性迁移把结果写进 `settings.json`
（标记 `fork-low-footprint.applied`），之后在设置中心改回什么就是什么。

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
- 时钟秒数实测只差 0.2 个百分点的单核占用，可以放心开着。
- 悬停放大 `magnify` 1.2~1.4（默认已降到 1.5）。
- Stage Manager 默认关闭；不用小组件可把 `widgets` 关掉。

## 验证（本机实测）

测试机：i5-4460（4C4T）/ Intel HD Graphics 4600 / 15.9 GB / Windows 11 26H2 build 26200，
上游 v3.0.0 对照。MSVC 14.44 + Windows SDK 10.0.26100 + .NET SDK 10.0.403 实构。

| 指标 | 上游 v3.0.0 | 本构建 |
| --- | --- | --- |
| 核心进程工作集 | ≈282 MB | ≈150 MB |
| 私有内存 | — | ≈87 MB |
| 空闲 CPU | — | 1.4 % 单核（约整机 0.35 %） |
| 空闲 GPU 引擎 | — | 0.03 % |
| GPU 共享内存 | — | 38.6 MB |
| 窗口采集亲和性 | 部分窗口被排除 | 全部 `WDA_NONE` |

启动前 30 秒会因加载字体、图标与托盘枚举短暂上到 10~30 % 单核，随后回落。
截图（GDI `CopyFromScreen`）可直接拍到玻璃栏，等价于录屏 / 远控看到的画面。

## 构建

- 本机（已验证）：`tools/build.ps1 -Zip`。需要 VS 2022 Build Tools（MSVC 14.44 + Windows SDK
  10.0.26100）、CMake 3.31、.NET SDK 10.0.403（`global.json` 锁定）。
- 云端：fork 的 Actions 页先点 `Enable workflows`，再 Actions → build → Run workflow。
- 设置契约（键集合 / 默认值 / 四路比对）完全未动，SettingsChecks 与上游一致。

## 未做

- 不检测 UU / OBS 进程自动切换：保持常开、手动关。
- 没有 DWM 注入 / 系统级折射（不改系统文件，不做自动校准）。

## 安装包（`installer/atrium.iss`）

Inno Setup 6.7，按用户安装，不需要管理员：

- 默认目录 `D:\Programs\Atrium`（没有 D: 的机器退回 `%LOCALAPPDATA%\Programs\Atrium`）。
- 开始菜单：Atrium、Atrium 设置、卸载 Atrium；桌面快捷方式可选。
- 安装前结束正在运行的 `Atrium.exe` / `Atrium.Settings.exe`，否则文件被占用。
- 卸载走应用自己的 `Atrium.exe --uninstall`（同目录 `Uninstall.ps1`），注册表里只有
  一条“Atrium”，不会出现两个卸载条目。
- 构建：`"%LOCALAPPDATA%\Programs\Inno Setup 6\ISCC.exe" installer\atrium.iss`（winget
  默认就装在这个用户目录；机器级安装在 `C:\Program Files (x86)` 也行），
  产物 `dist\Atrium-3.0.0-fork.1-x64-setup.exe`（约 62 MB）。
