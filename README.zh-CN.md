<p align="center"><img src="media/easycast-logo.png" width="180" alt="EasyCast"></p>

<h1 align="center">EasyCast 0.3.3</h1>

[English](README.md) · [Русский](README.ru.md) · **简体中文**

**EasyCast 是一款适用于 BananaOS 的 Dreamcast 模拟器，支持 Anbernic RG DS 和 RG DS Plus。** 它基于 [Flycast 2.7](https://github.com/flyinghead/flycast) 开发。你可以在上屏或下屏玩游戏，另一块屏幕可以显示带触控按钮的 VMU 面板，也可以只显示放大的 VMU 画面。

[下载 0.3.3](https://github.com/artmanul7/easycast/releases/tag/v0.3.3) · [双屏使用指南](docs/DUO.md) · [26 次测试的完整结果](docs/BENCHMARKS.md) · [优化实验记录](docs/EXPERIMENTS.md) · [编译指南](docs/BUILDING.md)

## 安装

打开 **BananaOS Store**，搜索并安装 **EasyCast**，然后从 **Apps** 启动。

- 将游戏镜像放入 `/data/roms/dreamcast`。支持 `.chd`、`.gdi`、`.cdi` 和 `.cue` 格式。使用 GDI 或 CUE 时，请保留它们引用的所有轨道文件。
- 如果你有 Dreamcast BIOS，可以将其放入 `/data/bios/dc`。

如需手动安装，请连接 Wi-Fi，将 [Install-EasyCast.sh](https://github.com/artmanul7/easycast/releases/latest/download/Install-EasyCast.sh) 保存到 `/data/store/tiles`，然后在 **Apps** 中运行 **Install-EasyCast**。安装程序会校验安装包并检查内核版本，安装完成后会自动删除安装脚本。

## 更新

你可以通过商店更新，也可以在模拟器中选择 **Settings → About → Check for updates → Install 0.3.3**。更新完成后，请退出并重新打开 EasyCast。

更新程序会保留上一版的运行文件和 `/data/banana/easycast/userdata` 目录中的存档、VMU 数据、屏幕设置及按键映射。建议先在游戏内保存到 VMU，再备份整个目录。测试版请使用独立的数据目录。

全新安装时，游戏画面的帧率显示和方向键与摇杆互换功能默认关闭。可在 **Settings → Video → Show FPS Counter** 和 **Settings → Controls → Swap D-Pad and analog stick** 中修改。VMU 面板会单独显示帧率。

## 0.3.3 版更新内容

- 加快了 Vulkan **Per Pixel** 模式下的透明效果处理，包括深度排序和全屏淡入淡出。玩《莎木》（Shenmue）时请使用 **Per Pixel**，以免透明效果显示异常。
- 降低了 ARM64 代码生成和纹理上传的 CPU 开销。《世嘉拉力 2》等 Windows CE 游戏仍启用 Full MMU。
- 加快了部分 YUV 视频纹理的更新。视频解码仍由游戏完成。
- 启动器检测到崩溃时，错误页面会显示版本、设备信息和相关日志。分享照片前，请检查画面中是否含有个人信息。

## RG DS 实测结果

我们在 **RG DS（3 GB 内存，BananaOS 0.8.0）** 上对比了 0.3.2 和带有性能统计功能的 0.3.3 候选版。两版都使用原生分辨率（1×），开启声音和 VMU 面板，关闭跳帧。下表为从相同即时存档载入各个场景后测得的模拟器平均帧率。

| 测试场景 | 平均 FPS（0.3.2 → 0.3.3） | 实测变化 |
|---|---:|---:|
| DOA2 · Per Triangle | 59.90 → 59.95 | 每帧 CPU 耗时减少 **10.7%** |
| DOA2 · Per Pixel | 32.31 → 50.13 | 帧率提升 55.2% |
| 莎木 · 笔记本 | 21.02 → 29.94 | 帧率提升 42.5% |
| 莎木 · 开场动画 | 28.72 → 29.71 | 帧率提升 3.5% |
| 疯狂出租车（Crazy Taxi） | 59.95 → 59.99 | 每帧 CPU 耗时减少 **6.2%** |
| 索尼克大冒险 2（Sonic Adventure 2） | 59.90 → 59.90 | 每帧 CPU 耗时减少 **7.0%** |
| 生化危机 3（Resident Evil 3）· 过场动画 | 53.91 → 59.93 | 帧率提升 11.2% |
| 世嘉拉力 2（Sega Rally 2）· Full MMU | 29.27 → 48.03 | 帧率提升 64.1% |

在原本就接近 60 FPS 上限的三个场景中，新版每帧消耗的 CPU 时间更少，GPU 利用率基本不变。我们没有测试续航时间。

**《世嘉拉力 2》仍未达到 60 FPS。** 两个版本在《莎木》开场不久都会出现一次短暂停顿。首次运行时，编译 Vulkan 图形管线也可能引起卡顿。[完整测试报告](docs/BENCHMARKS.md) 记录了 CPU、GPU、内存、帧间隔、缓存影响和测试局限。正式版已移除测试用的性能统计代码。

## RG DS 上的 Flycast 2.7 与 EasyCast 0.3.3 对比

这组测试中，我们为 Flycast 2.7 接入了 EasyCast 的 BananaOS 显示适配层。两款模拟器都使用相同的 Arm Vulkan 驱动、Per Triangle 渲染模式和即时存档，并关闭了 VMU 面板和基于性能分析的编译优化（PGO）。每项数据均为各版本两次短时测试的平均值。

| 游戏（1×） | Flycast FPS | EasyCast FPS | EasyCast 每帧 CPU 耗时降幅 |
|---|---:|---:|---:|
| DOA2 · Per Triangle | 48.29 | 60.00 | **23.3%** |
| 疯狂出租车 | 59.61 | 59.99 | **21.8%** |
| 索尼克大冒险 2 | 59.71 | 59.93 | **23.7%** |

**将内部分辨率调至 2× 后**，两款模拟器的 GPU 利用率都达到 99–100%，帧率几乎相同。EasyCast 的每帧 CPU 耗时减少了 11–16%。

## 双屏与按键

| 机型 | 屏幕 | 触控 | 内存 |
|---|---|---|---|
| RG DS | 两块 640×480 屏幕 | 上下屏均支持 | 3 GB |
| RG DS Plus | 两块 1024×768 屏幕 | 仅下屏支持 | 1 GB，系统和 GPU 共用 |

全新安装后，游戏默认显示在上屏。在 **Settings → Duo** 中可以互换屏幕、调节亮度，或选择仅显示 VMU。**互换屏幕会结束当前游戏并重启 EasyCast，请先存档。** 在 RG DS Plus 上，如果需要触控操作，请将面板放在下屏。游戏发送 VMU 画面之前，液晶屏上会显示兔狲图案。

| 掌机按键 | 默认功能 |
|---|---|
| B / A / Y / X | 分别对应 Dreamcast 的 A / B / X / Y |
| L1 / R1 | Dreamcast 左 / 右扳机键 |
| F（菜单键） | 打开模拟器菜单 |
| Select + F | 退出模拟器 |
| Select + ↑ / ↓ | 调节游戏屏幕亮度 |

默认按 **B** 确认，按 **A** 取消。在 **Settings → Controls** 中启用 **Nintendo-style menu buttons** 可互换菜单中的确认键和取消键，游戏内按键保持不变。重新映射按键后，可在 **Hotkeys (current bindings)** 查看当前快捷键。[双屏使用指南](docs/DUO.md) 还介绍了即时存档、屏幕键盘和快进功能。

## 兼容性

此版本适用于内核为 **`7.2.7-banana` 的 aarch64 版 BananaOS**。EasyCast 启动时会加载随附的 Mali Vulkan 驱动，退出时恢复 Panfrost。移植到其他设备时，还需要检查内核版本以外的硬件和驱动兼容性。

- **RG DS** 已在运行 BananaOS 0.8.0 的实机上测试 0.3.3。正式安装包也通过了 DOA2 即时存档和读档测试。
- **RG DS Plus** 曾在 BananaOS 0.7.0 上实测 0.3.2 的双屏功能。对于 0.3.3，目前只在电脑上检查了安装、依赖项、内核符号和设置。性能、触控和 1 GB 内存下的运行情况仍需实机验证。
- 两款机型均通过了使用 0.7.0 和 0.8.0 商店客户端进行的模拟安装与升级测试。结果仅适用于上述测试环境。

**GD-ROM Fast Loading** 默认关闭。开启后可能导致过场动画异常或游戏崩溃，《格兰蒂亚 II》（Grandia II）也可能受到影响。建议仅针对单个游戏尝试开启。如果启动器提示内核版本不匹配，请改用与当前内核匹配的安装包。

## 移植说明

[优化实验记录](docs/EXPERIMENTS.md) 总结了有效的改动、性能下降的情况和暂时搁置的方案。[早期开发记录](docs/DEVELOPMENT.md) 介绍了最初针对 RG DS Plus 的工作。有关启动器、内存、Vulkan 和内核集成的细节，请参阅[技术说明](docs/TECHNICAL.md)和[编译指南](docs/BUILDING.md)。

以下掌机或许可以复用 ARM64 动态重编译器和视频纹理处理方面的改进。我们尚未在这些设备上测试 EasyCast。移植前请核对具体硬件版本所用的芯片，并为每款设备适配驱动、屏幕和按键，检查内存占用。

**RK3566**

- **Anbernic** — RG353M, RG353P, RG353PS, RG353V, RG353VS, RG503, RG ARC-D, RG ARC-S
- **Powkiddy** — RGB10 Max 3, RGB20 Pro, RGB20SX, RGB30, RK2023, X35H, X35S, X55
- **MINILOONG** — Pocket 1
- **Miyoo** — Flip
- **Game Kiddy** — GKD Mini Plus, GKD Mini Plus Classic
- **GameMT** — E5 Plus, E6 Plus
- **Game Console** — R40S, R46S

**RK3562**

- **AISLPC** — RG52 MINI, Pocket AIS, RG43H PRO, RG43V PRO

## 源码与致谢

[更新日志](CHANGELOG.md) · [下载 GPL 源码包](https://github.com/artmanul7/easycast/releases/download/v0.3.3/easycast-0.3.3-gpl-sources.tar.gz) · [反馈问题](https://github.com/artmanul7/easycast/issues)

EasyCast 基于 Flycast 开发，采用 [GPL 许可证](LICENSE) 发布。源码包包含修改后的 SDL2、内核模块源码和构建所需文件。随附的 Arm/Rockchip 专有用户空间驱动来自 [ROCKNIX/libmali](https://github.com/ROCKNIX/libmali)，保留原版，适用随附的独立许可证。游戏文件请自行准备。EasyCast 与世嘉（SEGA）无隶属关系。开发过程中使用了 AI 辅助工具。

感谢 **BananaOS 社区**、所有参与实机测试、反馈问题和分享测试数据的朋友，以及 Flycast、各个分支项目、BananaOS 和图形驱动的开发者。反馈问题时，请尽量附上游戏名称、具体场景、设备型号、系统版本、视频设置和复现步骤。
