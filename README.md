<p align="center"><img src="media/easycast-logo.png" width="180" alt="EasyCast logo"></p>

<h1 align="center">EasyCast 0.3.3</h1>

**Dreamcast on the Anbernic RG DS and RG DS Plus with BananaOS.** EasyCast is a fork of [Flycast 2.7](https://github.com/flyinghead/flycast). Play on either display and use the other as a live VMU, a touch dashboard or a larger LCD.

[Release](https://github.com/artmanul7/easycast/releases/tag/v0.3.3) · [Duo guide](docs/DUO.md) · [26 runs](docs/BENCHMARKS.md) · [Experiments and code](docs/EXPERIMENTS.md) · [Build](docs/BUILDING.md)

## Install

Open the **BananaOS Store**, install **EasyCast** and start it from **Apps**. Put your own games in `/data/roms/dreamcast` (`.chd`, `.gdi`, `.cdi` or `.cue`). An optional Dreamcast BIOS goes in `/data/bios/dc`. Keep all tracks with each cue sheet or GDI.

For manual installation, connect to Wi-Fi and put [Install-EasyCast.sh](https://github.com/artmanul7/easycast/releases/latest/download/Install-EasyCast.sh) in `/data/store/tiles`. Launch **Install-EasyCast** under Apps. It verifies the archive checksum and kernel, installs EasyCast and removes the installer.

## Update

Use the Store or **Settings → About → Check for updates → Install 0.3.3**. Quit and reopen EasyCast. The updater keeps the previous runtime and preserves `/data/banana/easycast/userdata`, including saves, VMUs, display choices and button mappings. Make an in-game VMU save and back up that folder before upgrading. Keep experimental profiles separate.

Fresh installs start with **Show FPS Counter** and **Swap D-Pad and analog stick** off. On an existing profile you can change them under **Settings → Video** and **Settings → Controls**. The VMU dashboard has its own FPS readout.

## What changed

- Faster Vulkan Per Pixel transparency, including depth ordering and full-screen fades. For **Shenmue**, choose **Per Pixel** to avoid transparency artifacts.
- Less CPU work in ARM64 code generation and texture uploads. Full MMU remains enabled for Windows CE games such as Sega Rally 2.
- Faster updates for compatible YUV video textures. The game still decodes its video.
- If the launcher detects a crash, the error screen includes the version, device and relevant log lines. Review the photo for private information before sharing it.

## Results on RG DS

We compared 0.3.2 and the instrumented 0.3.3 candidate on **RG DS, 3 GB, BananaOS 0.8.0**, with sound, dashboard, native resolution and frame skipping off. Values are mean emulator FPS in specific save-state scenes. A 60 FPS ceiling hides some CPU savings.

| Scene | 0.3.2 → 0.3.3 | Change |
|---|---:|---:|
|DOA2 Per Triangle|59.90 → 59.95|+0.1%|
|DOA2 Per Pixel|32.31 → 50.13|+55.2%|
|Shenmue notebook|21.02 → 29.94|+42.5%|
|Shenmue intro|28.72 → 29.71|+3.5%|
|Crazy Taxi|59.95 → 59.99|+0.1%|
|Sonic Adventure 2|59.90 → 59.90|0.0%|
|Resident Evil 3 movie|53.91 → 59.93|+11.2%|
|Sega Rally 2 Full MMU|29.27 → 48.03|+64.1%|

**Sega Rally 2 still falls short of 60 FPS.** Shenmue has an early pause in both versions. The first run may also stutter while Vulkan pipelines compile. The [full report](docs/BENCHMARKS.md) covers CPU, GPU, memory, frame intervals, cache effects and test limits. The public binary omits the benchmark instrumentation.

## Screens and controls

| Model | Displays | Touch input | Memory |
|---|---|---|---|
| RG DS | Two 640×480 panels | Both screens | 3 GB |
| RG DS Plus | Two 1024×768 panels | Bottom only | 1 GB shared with the OS and graphics |

On a fresh install the game starts on top. Open **Settings → Duo** to switch screens, change brightness or choose VMU only. Save first. Switching screens restarts EasyCast and ends the current game. On Plus, keep the dashboard on the bottom to use touch controls. The cat stays on the LCD until the game sends VMU data.

| Physical control | Default action |
|---|---|
| B / A / Y / X | Dreamcast A / B / X / Y |
| L1 / R1 | Dreamcast left / right trigger |
| F (Menu) | Emulator menu |
| Select + F | Quit |
| Select + Up / Down | Game screen brightness |

**B** confirms and **A** cancels by default. **Settings → Controls → Nintendo-style menu buttons** reverses these in menus only. For remapped controls see **Hotkeys (current bindings)**. The [Duo guide](docs/DUO.md) covers saving, the keyboard and fast-forward.

## Compatibility

This release targets **aarch64 BananaOS with kernel `7.2.7-banana`**. EasyCast loads the bundled Mali Vulkan stack for a session and restores Panfrost on exit. A matching kernel version alone cannot guarantee a working port.

- **RG DS** received the physical 0.3.3 test on BananaOS 0.8.0. The release archive also passed a DOA2 save and reload check on the handheld.
- **RG DS Plus** had physical Duo tests with 0.3.2 on 0.7.0. For 0.3.3 we checked installation, dependencies, kernel symbols and settings on a PC. Performance, touch and memory pressure with 1 GB still need a physical Plus test.
- Both models passed simulated Store installs and upgrades with the 0.7.0 and 0.8.0 Store clients. Results here apply only to the configurations tested.

**GD-ROM Fast Loading** stays off by default. It can disrupt movies or cause crashes, including in Grandia II. Try it per game only. If the launcher reports a kernel mismatch, use a build matching the installed kernel.

## Porting EasyCast

The [experiment log](docs/EXPERIMENTS.md) covers successful changes, regressions and approaches we set aside. The [earlier development notes](docs/DEVELOPMENT.md) cover the original RG DS Plus work. See the [technical notes](docs/TECHNICAL.md) and [build guide](docs/BUILDING.md) for the launcher, memory, Vulkan and kernel integration.

**Potential targets for source ports** include the devices below. The BananaOS archive and its kernel module are specific to the target system. A port needs its own GPU integration, display handling, controls, memory budget and testing.

| Hardware family | Examples for port developers |
|---|---|
| RK3566 | Anbernic RG353 series, RG503 and RG ARC series, Powkiddy RGB30, RK2023, RGB20SX and X55, Miyoo Flip |
| RK3562 | [AISLPC RG52 MINI](https://aislpc.com/blogs/user-manual/aislpc-rg52-mini-user-manual), [Pocket AIS, RG43H PRO and RG43V PRO](https://aislpc.com/pages/download-center) |

AISLPC lists a shared RK3562 firmware target for these four models. The ARM64 recompiler and video upload work are candidates for reuse. We have no EasyCast performance or driver compatibility results on these devices.

## Sources and acknowledgements

[Changelog](CHANGELOG.md) · [GPL source bundle](https://github.com/artmanul7/easycast/releases/download/v0.3.3/easycast-0.3.3-gpl-sources.tar.gz) · [Issues](https://github.com/artmanul7/easycast/issues)

The emulator is based on Flycast and distributed under the [GPL](LICENSE). The source bundle includes the patched SDL2 and kernel module sources and build inputs. The unchanged proprietary Arm/Rockchip userspace driver from [ROCKNIX/libmali](https://github.com/ROCKNIX/libmali) is covered by its own included licence. Supply your own game files. EasyCast is independent of SEGA. AI assisted development.

Thank you to the **BananaOS community**, everyone who tested on real hardware, reported bugs or shared measurements, and the developers behind Flycast, its forks, BananaOS and the graphics stack. Reports with the game, scene, hardware, OS version, video settings and reproduction steps are especially useful.

## По-русски

Установите EasyCast в магазине BananaOS или обновите через **Settings → About → Check for updates**. Игры лежат в `/data/roms/dreamcast`. В разделе **Duo** можно настроить второй экран, VMU и яркость. Перед сменой экранов сохранитесь. В Shenmue выбирайте Per Pixel. На RG DS Plus сенсор работает только снизу. Замеры 0.3.3 проведены на обычной RG DS.
