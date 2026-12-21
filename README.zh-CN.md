<p align="center"><img src="assets/branding/wsm-icon.png" width="128" alt="WSM 图标"></p>
<h1 align="center">WSM</h1>
<p align="center"><strong>Windows Subsystem for macOS</strong><br>如同 WSL 一样——但面向 macOS 应用。</p>
<p align="center"><img src="assets/branding/release-badge.svg" alt="Release 0.2.9"> <img src="assets/branding/platform-badge.svg" alt="Windows x64 and Windows on ARM64"> <img src="assets/branding/runtime-badge.svg" alt="macOS Tahoe"></p>
<p align="center"><a href="README.md">English</a> · 简体中文</p>

WSM 将 Mac 应用直接带到你的 Windows 桌面上。受 WSL“聚焦应用本身”的工作流启发，WSM 会自动帮你处理 macOS 的安装、启动和后台服务。你可以直接从 WSM、开始菜单或桌面快捷方式打开受支持的 Mac 应用，让它们以独立窗口的形式与你的 Windows 应用并排运行。

完成初始化后，你可以通过 WSM 应用库添加应用，或在文件资源管理器中直接打开受支持的 Mac 安装包。WSM 支持将应用窗口集成到 Windows 任务栏、创建开始菜单与桌面快捷方式，并提供剪贴板共享和 Windows 磁盘访问。macOS 运行环境还可以在空闲时自动暂停，并在需要时迅速唤醒。

> **已可用于日常使用：** 搭载 macOS Tahoe (26) 的 WSM 目前已基本稳定，适合日常使用（包括受支持的 Mac 应用、Xcode 和 iOS Simulator）。具体应用和硬件兼容性仍可能因环境而异。**macOS 27 仍为实验性支持**，目前还在持续完善中；部分工作流、菜单与滚动体验可能会较慢。

在提交新问题前，请先搜索现有的 [Issues](https://github.com/mxhm11cr/WSM/issues)。如果已有匹配的问题，请将你的详细信息补充在对应 Issue 下，并附上 WSM 诊断报告；若是安装阶段的问题，请一并附上相关日志和屏幕截图，以便复现与排查。

[下载 0.2.9](https://github.com/mxhm11cr/WSM/releases/download/v0.2.9/WSM-Setup-0.2.9.exe) · [快速开始](#快速开始) · [Discord](https://discord.gg/xYSAg4SfAJ) · [功能特性](#功能特性) · [界面截图](#界面截图) · [性能表现](#性能表现) · [工作原理](#工作原理) · [常见问题](#常见问题)

> **请仅从官方渠道下载：** 请通过[本仓库的 Releases 页面](https://github.com/mxhm11cr/WSM/releases)获取 WSM。切勿从其他第三方网站、镜像站下载安装程序或重新打包的构建版本。

## 实机运行演示

### 在 Windows 上运行 iOS Simulator

https://github.com/user-attachments/assets/9007e6b3-848b-4b0f-9528-843d5ef581c4

[观看完整 iOS Simulator 视频](docs/media/ios.mp4)

iOS Simulator 现已从实验性功能转为正式支持。为获得最佳体验，建议使用**至少 16 GB 内存**的电脑，并在 WSM 设置中为 macOS 运行环境分配**至少 8 GB 内存以及建议 6 个及以上的 vCPU**。

### 在 Windows 上运行 Xcode

https://github.com/user-attachments/assets/7b23a0ef-dd69-4a2f-863e-96a033fb521e

[观看完整 Xcode 视频](docs/media/xcode.mp4)

### 在 Windows 上运行 GarageBand

https://github.com/user-attachments/assets/bd40b507-60a3-48b9-a1b2-0593067ff6a4

[观看完整 GarageBand 视频](docs/media/garage.mp4)

### Logic Pro — 社区用户截图

![在 WSM 中运行 Logic Pro — 由用户贡献的截图](docs/media/logicpro.webp)

由 WSM 用户提供的 Logic Pro 运行截图。具体应用表现和工作流可能因环境而异。

### 在 Windows 上运行 Safari

https://github.com/user-attachments/assets/e5e10dcc-f928-4ec8-910c-68377bc18349

[观看完整 Safari 视频](assets/videos/safari.mp4)

### WSM 应用库

https://github.com/user-attachments/assets/dc418428-faef-4d71-acfd-998a7267f0c0

[观看完整应用库视频](assets/videos/library.mp4)

## 0.2.9 新增内容

- **Mac 模式：** 可在 **Settings > Mac mode（设置 > Mac 模式）** 中将完整的 macOS 桌面放入单个窗口运行，也可继续使用彼此独立的 Mac 应用窗口。
- **更稳定的安装流程：** 自动处理恢复模式（Recovery）语言选择界面、安装中途跳回恢复模式时自动重试，并明确提示被系统拦截的程序或损坏的运行环境条目。
- **更好的桌面集成：** 优化标题栏拖拽、窗口四边缩放、连续圆角、菜单显示以及非美式键盘布局输入。
- **更清晰的诊断日志：** 统一写入主日志 **logs/wsm.log**（包含系统配置、安装阶段和报错信息），并支持从 **Settings > Help（设置 > 帮助）** 一键导出诊断报告。
- **13 种界面语言**（含土耳其语），并支持在设置中直接于 macOS 27 与 Tahoe 之间来回切换。

详细变更、更新步骤和已知问题请参阅 [0.2.9 发布说明](docs/RELEASE-0.2.9.md)。

## 功能特性

- **独立应用窗口** — macOS 应用直接与 Windows 应用并排显示，并拥有各自独立的任务栏图标。
- **Mac 模式** — 可选项（Settings > Mac mode）：在单个可调大小的窗口中显示完整的 macOS 桌面、菜单栏、程序坞（Dock）和全部应用；按 `F11` 可进入全屏，关闭窗口后可通过设置中的**打开（Open）**按钮随时唤回。
- **原生手感的大小调节与菜单** — 支持直接拖拽应用窗口边缘缩放；应用缩放跟随 Windows 显示缩放比例，鼠标悬停顶部即可弹出应用真实的文件、编辑、视图等菜单栏。
- **全屏应用** — 点击绿色窗口按钮、按 `F11` 或 `Alt+Enter` 即可进入全屏；按 `Esc` 恢复原先窗口大小。
- **应用库与安装管理** — 在 WSM 内管理应用，或直接打开受支持的 `.dmg`、`.pkg` 和 `.app` 文件进行安装。
- **系统应用文件夹** — 内置 38 个 macOS 原生系统应用，包括访达（Finder）、系统设置、终端、活动监视器、控制台、磁盘工具、计算器、备忘录和预览等。
- **Xcode 工作流** — 自动处理首次启动组件安装与许可协议确认，包括 Xcode 更新后的首次启动流程。
- **iOS Simulator** — 与 Windows 应用同屏运行模拟器设备；自 0.2.6 起提供更轻量的设备配置并正式支持日常使用。
- **高响应画面流式传输与输入** — 应用窗口约 60 fps 刷新率，更低的键盘/点击延迟，新装环境默认保留 macOS 动画效果。
- **受支持硬件上的 GPU 加速** — 通过虚拟 GPU 暴露 Metal 图形支持（仍受限于宿主机显卡驱动及硬件兼容性）。
- **单一安装包同时支持 x64 与 ARM64 电脑** — 在受支持的 Intel/AMD 平台上使用硬件虚拟化，在 Windows on ARM64 上通过软件模拟运行环境。
- **深度桌面集成** — 快捷方式、剪贴板共享、AltGr 输入、文件拖拽打开，以及在访达中直接访问 Windows 文件夹。
- **运行环境设置与更新** — 可自定义 CPU 与内存分配、开启空闲自动回收内存、查看和修改运行环境密码，以及检查 WSM 更新。

## 快速开始

### 系统要求

- Intel/AMD x64 平台的 Windows 10（21H2 及以上）或 Windows 11；Windows 11 on ARM64（通过 x64 仿真层）使用同一个安装包。
- 若需 x64 硬件加速：需在固件（BIOS/UEFI）中启用虚拟化，并开启 Windows Hypervisor Platform（Windows 虚拟机监控程序平台）。
- 最低 6 GB 内存；若多任务同时运行，建议配备更大内存。
- 支持 Vulkan 的 GPU；强烈建议使用 SSD 并为 macOS 预留充足可用空间。
- 初次安装需要联网。

### Xcode 与 iOS Simulator 资源建议

| 工作负载 | Windows 电脑最低内存 | 分配给 macOS 的内存 | CPU 核心分配 |
| --- | --- | --- | --- |
| 仅 Xcode（不运行 iOS Simulator） | 8 GB | 约 4 GB | 根据工作负载和可用核心数酌情分配 |
| 运行 iOS Simulator | 16 GB | 至少 8 GB | 建议分配 6 个及以上 vCPU 以获得最佳体验 |

以上资源配额均可在 WSM 设置中调整。请务必为 Windows 本身及其他应用保留足够的内存和 CPU 资源；大型工程或同时开启多个模拟器设备会消耗更多资源。

### Windows on ARM64

`WSM-Setup-0.2.9.exe` 同样可安装在 Windows on ARM64（包括骁龙处理器设备）上。WSM 本体通过 Windows 的 x64 仿真层运行，而 x86-64 macOS 客体机使用 QEMU 的 TCG 软件 CPU 模拟。因此安装、首次启动以及 CPU 密集型应用的耗时都会比使用 WHPX 的 x64 电脑慢数倍；显卡驱动支持情况仍然适用，且 x86-64 客体机本身的应用架构限制依然存在。

AMD/ARM 支持改动目前主要由开发者在 Intel 电脑上完成验证，对真实 AMD 与 ARM64 硬件的覆盖仍在持续扩展中。如果遇到与特定平台相关的故障，请附上 WSM 诊断报告。

### 安装步骤

1. 下载 [WSM-Setup-0.2.9.exe](https://github.com/mxhm11cr/WSM/releases/download/v0.2.9/WSM-Setup-0.2.9.exe)。
2. 运行安装程序并选择 WSM 的安装位置。
3. 打开 WSM，按照安装向导完成 macOS 运行环境的准备。
4. 添加受支持的安装包或从应用库中选择内置应用，然后通过 WSM 或桌面/开始菜单快捷方式启动。

WSM 安装包本身不包含 macOS 磁盘镜像；初始化过程会直接从 Apple 下载 macOS。运行环境完全关机后的首次启动耗时，会比已在运行或休眠唤醒时更长。

在配备 **SSD 且开启硬件加速的 x64 电脑**上，完整的初始 macOS Tahoe (26) 安装大约需要 **40–60 分钟**（包含下载和安装）。这只是估算值：网络速度、存储介质、硬件性能和后台负载都会影响总时长，机械硬盘或 ARM64 软件模拟耗时可能会显著增加。安装向导会检测磁盘类型并在使用慢速磁盘前给出提醒。在开发测试中，全新的基础运行环境在安装完成后约占 20 GB 空间；下载与安装过程需要额外的临时空间，后续安装应用也会增加空间占用。

如需更新现有安装：请先保存 Mac 文档，从系统托盘完全退出 WSM，然后运行新版安装程序覆盖安装到同一 WSM 目录即可。请保留现有运行环境磁盘；常规 WSM 版本更新无需重新下载或重装 macOS。

### 卸载方法

请先保存你的 Mac 文档，然后通过 Windows 的 **设置 > 应用 > 已安装的应用** 卸载 WSM。卸载程序会：

- 停止 macOS 运行环境并关闭 WSM；
- 删除 WSM 程序文件、开始菜单与桌面快捷方式、所有 Mac 应用的快捷方式、WSM 及 Mac 应用的任务栏固定项、`.dmg`/`.pkg`/`.app` 文件关联以及开机自启项；
- 清理 WSM 保存在安装目录外的文件：位于 `%LOCALAPPDATA%\WSM` 的运行环境 SSH 密钥副本，位于 `%TEMP%` 中的帧缓冲、更新安装包和诊断报告，以及日志文件与 WSM 窗口的浏览器缓存；
- 询问是否同时删除 macOS 运行环境（包括 macOS 系统本身、已安装的 Mac 应用、应用内文档以及下载的安装器）。选择**否（No）**可保留它们以便日后在原目录重装；静默卸载会默认保留。

WSM 不会安装任何 Windows 系统服务、计划任务或驱动程序，且仅在当前用户账户（`HKCU`）下写入注册表。Windows Hypervisor Platform 会保持开启状态；如无其他软件依赖它，可在**启用或关闭 Windows 功能**中手动关闭。

如果你选择保留运行环境，它会留在 WSM 文件夹中（默认为 `%LOCALAPPDATA%\Programs\WSM`）：其中 `runtime` 存放 macOS 及其配置，`cache` 存放下载缓存与工具。如果你当初通过**选择存储位置（Choose storage location）**将其移动到了其他目录，磁盘镜像和安装器位于 `runtime\config\storage-path.txt` 记录的路径中。手动删除这些目录即可彻底清除全部数据。

## 界面截图

**Windows 桌面上的 Xcode**

![完整 Windows 桌面上的 Xcode](docs/media/s4.png)

**Windows 桌面上的 GarageBand**

![完整 Windows 桌面上的 GarageBand](docs/media/s3.png)

**Windows 桌面上的 Mac App Store**

![完整 Windows 桌面上的 Mac App Store](assets/screenshots/s2.png)

**Windows 桌面上的 Safari**

![完整 Windows 桌面上的 Safari](assets/screenshots/s1.png)

## 性能表现

在 **0.2.8** 中，实验性 macOS 27 运行环境在测试用 SSD 电脑上约 **100 秒**即可进入桌面，相比 0.2.7 的 **577 秒**大幅提速；SSH 与应用访问在约 50 秒时即就绪。以上为实测观察结果，不代表所有电脑的保证时长。macOS 27 自身的构建过程仍可能需要数小时；在实测的 Safari 大页面滚动场景下帧率约为 10–15 fps，部分菜单打开仍需 2–4 秒。更多测试数据与限制请参见 [0.2.8 发布说明](docs/RELEASE-0.2.8.md)。

以下为 0.2.6 开发阶段针对渲染与输入路径的实测对比（不保证所有宿主机或应用均达到同等延迟）：

| 指标 | 此前版本路径 | 0.2.6 |
| --- | --- | --- |
| 应用窗口画面帧率 | 约 30 fps | 约 60 fps |
| 按键到画面显示延迟 | 约 200 ms | 中位数 31 ms |
| 点击到画面显示延迟 | — | 约 29 ms |
| 全屏内容变化延迟 | 约 218 ms | 约 57 ms |

画面会在 macOS 提交帧时立即读取，避免了以往等待显示器刷新带来的额外延迟；键盘轮询间隔从 8 ms 缩短至 1 ms。新安装的运行环境会保留 macOS 原生动画效果，旧环境则沿用当前的“减弱动态效果”偏好设置。开启单个设备时，轻量版 iOS Simulator 配置文件在开发测试中的运行环境空闲 CPU 占用约为 57%；该负载之外的空闲 CPU 占用保持不变。

在配备 SSD 且开启硬件加速的 x64 电脑上，macOS Tahoe (26) 初始安装总耗时预计为 **40–60 分钟**（实验性的 macOS 27 构建另算，可能需要数小时）。以下保留早期 **0.2.5 在同一台较慢测试机上的安装耗时对比**以供参考（与上方 0.2.6 输入测试为不同测试集）：

| 指标 | 改进前 | 0.2.5 |
| --- | --- | --- |
| 较慢测试机上的完整安装耗时 | 139 分钟 | 82 分钟 |
| 安装器准备/复制阶段 | 约 16 分钟 | 4 分钟以内 |
| 磁盘准备 | 94 秒 | 30 秒 |
| 磁盘选择 | 65 秒 | 20 秒 |
| 离线阶段安装 | 4.5 分钟 | 约 3 分钟 |

正常情况下安装程序会直接从安装器磁盘运行，省去了约 17 GB 的文件复制并同等降低了安装峰值磁盘占用；若直连路径不可用，仍保留了基于复制的回退方案。

实际表现取决于硬件、存储介质、具体应用及系统配置。更多背景信息请参阅[性能说明](docs/PERFORMANCE.md)。

上述均为示例测试数据，并非针对所有应用的保证耗时或端到端延迟。在机械硬盘上冷启动和首次打开应用仍会明显偏慢，偶发的输入或显示延迟问题仍在持续排查优化中。

## 工作原理

WSM 在后台准备并启动 macOS 运行环境，再将其内部的应用窗口无缝连接到 Windows 桌面。后台服务负责追踪 Mac 窗口位置，并将画面内容与键鼠输入分别投递到对应的 Windows 独立窗口中；WSM 管理器提供安装向导、应用库和设置界面；macOS 内部的服务负责应用集成与资源共享。底层运行环境由 QEMU 及虚拟图形栈驱动，在受支持的 x64 电脑上采用 Windows Hypervisor Platform 硬件加速，在 Windows on ARM 上则采用软件 CPU 模拟。

```text
Windows 桌面与 WSM 管理器
        ↓
宿主机后台服务与窗口合成器
        ↓
受控 macOS 运行环境与集成服务
        ↓
macOS 应用程序
```

## 项目结构

- `src/wsm-core` — 宿主机环境检测与运行环境管理。
- `src/wsm-runtime` — 后台守护服务、应用管理、初始化安装与窗口流式传输。
- `src/wsm-compositor` — Windows 端独立窗口合成器。
- `src/wsm-manager` — 安装向导与应用库用户界面。
- `src/wsm-guest` 与 `src/wsm-guest-agent` — macOS 客体机侧脚本与集成组件。
- `src/wsm-services` 与 `src/wsm-proto` — 系统服务与共享通信协议定义。
- `tests` — 核心测试套件；`packaging` — 发布包与安装程序构建脚本。

## 常见问题

### Mac 应用是如何融入 Windows 桌面的？

WSM 在应用窗口背后统一管理 macOS 的安装、启动、后台服务和桌面集成。你可以从应用库、开始菜单或桌面快捷方式启动 Mac 应用，在任务栏看到它们各自的独立图标，并通过共享文件夹直接读写 Windows 文件。用 WSL 作类比是为了说明这种“按应用集成”的使用方式；具体兼容性仍取决于各应用自身和所选 macOS 版本。

### 所有 Mac 应用都能运行吗？

兼容性取决于具体应用、其架构（x86-64 / Apple Silicon）以及系统依赖，部分应用或系统级集成可能暂不支持。

### 可以访问 Windows 文件吗？

WSM 会通过 `~/Windows` 将 Windows 磁盘挂载到 macOS 中。部分应用在首次读取共享卷时可能会弹出访问权限询问。

### 为什么首次启动比较慢？

macOS 运行环境在完全关机后需要经历一次冷启动；如果运行环境已经在运行或从休眠状态恢复，打开应用通常会快得多。强烈建议将运行环境放在 SSD 上。

### macOS 的用户密码是什么？

WSM 会创建一个名为 `wsm` 的 macOS 用户并生成随机密码，开机时自动登录。当某个 Mac 应用弹出管理员密码输入框时，请打开 WSM 的 **设置 > 运行环境密码（Runtime password）** 并点击**显示（Show）**查看，也可以在那里修改密码。

### 支持 Windows 10 吗？

支持，Windows 10 21H2 及以上版本（以及 Windows 11）均可使用，需开启 Windows Hypervisor Platform。

### Windows Defender 提示 WSM 有风险怎么办？

由于 WSM 安装程序和可执行文件目前尚未进行代码签名，SmartScreen 和部分杀毒软件可能会将其标记为未知应用。请务必仅从本仓库的 Releases 页面下载 WSM。

### GPU 被拒绝，或安装卡在 42%

macOS 的 GPU 加速（reims-vgpu）需要支持特定特性的 Vulkan 1.3 驱动，部分较老的核显（如 Intel UHD 6xx、部分 Iris Xe 驱动）缺少这些特性。此时 WSM 会自动切换至兼容图形模式（VMware SVGA，无 3D 加速）；你可以在**设置 > 性能 > 图形（Settings > Performance > Graphics）**中查看当前模式并手动切换。

如果 macOS 恢复模式在安装继续前弹出语言选择界面，安装向导会自动以英语确认（请保持选中英语）。如果依然卡在 42% 并提示 `"WSM couldn't take control of the macOS installer"`，请将 WSM 目录下的 `logs/provision.log` 和 `cache/tmp/prov_screen.ppm` 打包（ZIP）提交 Issue——截图可以帮助确认恢复模式当时停在什么界面。

### 安装一直停在 58–63%

macOS 在安装中途有时会自动重启回到恢复模式。WSM 安装向导会在约 2 分钟内检测到这一情况，并在同一块虚拟磁盘上重新发起安装，无需重新下载 macOS。若连续三次回到恢复模式，安装向导会停止并给出报错信息；请将 WSM 目录下的 `logs/provision.log` 和 `logs/last-installer-screen.ppm` 打包提交 Issue。

### AMD 核显下应用窗口一直黑屏

锐龙核显通常默认只分配 512 MB 专用显存，当 macOS 合成首批窗口时容易触发显卡驱动重置。连续发生两次后，WSM 会自动切入兼容图形模式。如果想继续使用 GPU 加速，请在 BIOS/UEFI 中将核显显存大小（通常名为 **UMA Frame Buffer Size**，位于 AMD CBS > NBIO > GFX Configuration 下）调高至 2–4 GB，然后在设置中重新切换回 GPU 加速。

### 安装时无法连接 Apple 或 GitHub

安装向导需要从 Apple（`swscan.apple.com`）下载 macOS 以及从 GitHub 下载 OpenCore。在网络受限环境下，请连接 VPN，或者在安装界面选择 **使用已有安装器…（Use an installer I already have…）** 并选取此前由 WSM 下载好的 `macOS-…-offline-installer.img`（在本机或其他电脑下载的均可）。

### 可以运行其他版本的 macOS 吗？

WSM 默认安装 macOS Tahoe (26)。**macOS 27** 为实验性功能：在开启 GPU 加速的 Tahoe 环境中，可通过 **设置 > macOS > 构建 macOS 27（Build macOS 27）** 借助 [Liberator](https://github.com/nullmoth/liberator)（nullmoth 开发，遵循 PolyForm Noncommercial 1.0.0；WSM 会从官方发布页下载并校验）在 26 旁构建 27。此过程需要约 **100 GB 可用空间**，构建加安装耗时**数小时**（明显长于普通 Tahoe 安装）。建议在不需要重度使用电脑时执行，并保持电脑接通电源且联网。设置界面会展示构建进度，即使关闭 WSM 或重启 Windows，再次打开也会从已保存阶段断点续传。完成后将默认启动 macOS 27，之后可通过**移除 macOS 26** 回收 Tahoe 占用的空间（恢复分区会保留）。该实验性流程目前仅在一台配备 NVIDIA 显卡的电脑上完整验证过。

## 路线图

- 持续优化输入延迟、滚动流畅度、应用加载速度与安装稳定性。
- 拓展 Xcode 工作流及不同硬件平台的应用兼容性。
- 探索更多 macOS 生态集成能力（如 iMessage 和隔空投送 AirDrop）；仅打包应用本身并不代表其在线服务可以直接可用。
- 持续提升应用兼容度与桌面集成体验。
- 探索更轻量的运行环境模式。

## 从源码构建

原生组件采用 C++20、CMake、MSVC 与 WebView2 开发。请将 `Microsoft.Web.WebView2` SDK 解压到 `third_party/webview2`，或配置 `-DWSM_WEBVIEW2_DIR=<SDK 目录>`。Windows CI 工作流记录了固定版本的 SDK，并负责构建原生目标和运行部分无头测试。打包完整发行版还需要准备好的运行环境二进制与固件；CI 构建通过并不代表真实的 macOS 安装、应用或设备功能已验证可用。

构建环境要求：

- Visual Studio 2022 及以上版本（或 Build Tools），需勾选**使用 C++ 的桌面开发**（MSVC v143+ 与 Windows 10/11 SDK）；
- CMake 3.25 及以上版本；
- `Microsoft.Web.WebView2` NuGet 包（版本与 `.github/workflows/ci.yml` 中固定版本一致），解压至 `third_party/webview2`。

```powershell
cmake -S . -B build/native -G "Visual Studio 17 2022" -A x64
cmake --build build/native --config Release --parallel
ctest --test-dir build/native -C Release --output-on-failure -E wsm_runtime_storage_tests
```

测试默认使用 `%TEMP%`，因此可在任意盘符和目录下运行。`wsm_runtime_storage_tests` 会在其他磁盘创建目录联接（Junction），故上方命令排除了该测试。`scripts/build-reims-vgpu.ps1` 用于使用 `<WSM 文件夹>\toolchains\msys64` 中的便携版 MSYS2 工具链构建 `<WSM 文件夹>\upstream\reims-vgpu` 中的 GPU 运行时；该脚本默认以自身所在目录或 `%WSM_ROOT%` 作为 WSM 根目录。

## 贡献、支持与安全

发起 PR 前请先阅读 [CONTRIBUTING.md](CONTRIBUTING.md)。涉及行为变更的改动在合入前必须在真实 WSM 环境中完成测试验证；尚未实测的改动请先保留为 Draft PR，等待维护者或可信测试人员验证。安装与运行问题请使用 [Issue 表单](https://github.com/mxhm11cr/WSM/issues/new/choose) 提交，并参考[诊断指南](SUPPORT.md)。请遵守[社区行为准则](CODE_OF_CONDUCT.md)。

欢迎加入 [WSM Discord 社区](https://discord.gg/xYSAg4SfAJ)交流讨论、寻求帮助与反馈测试情况。但可复现的 Bug 仍建议通过 GitHub Issue 表单提交，以便将日志与进度集中追踪。

如发现安全漏洞，请按照 [SECURITY.md](SECURITY.md) 中的指引私下报告，切勿在公开 Issue 中披露利用细节。

## 开源许可与署名

除非另有说明，WSM 原创代码与文档均采用 [Apache-2.0](LICENSE) 许可证授权。请按照许可证要求保留适用的版权、许可与署名声明（包括 [NOTICE](NOTICE)）并标明修改内容。第三方组件保留其各自原有许可证，详见 [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md)。媒体素材、第三方应用界面及商标不作为 WSM 源代码重新授权。

## 致谢

WSM 基于 QEMU、reims-vgpu、OpenCore、EDK2 及其他开源项目构建。macOS 及相关商标归 Apple Inc. 所有；Windows 归 Microsoft Corporation 所有。WSM 为独立开源项目，与上述两家公司均无任何关联。

## Star 趋势

<a href="https://gitstars.io/repo/github/mxhm11cr/WSM">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="https://gitstars.io/api/embed/gitstars.svg?provider=github&repo=mxhm11cr%2FWSM&theme=dark&range=90d&metric=stars">
    <img alt="mxhm11cr/WSM 的 GitHub Star 趋势" src="https://gitstars.io/api/embed/gitstars.svg?provider=github&repo=mxhm11cr%2FWSM&theme=light&range=90d&metric=stars">
  </picture>
</a>
