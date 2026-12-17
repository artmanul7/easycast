# Changelog

## 0.3.3

This release improves Vulkan Per Pixel transparency, ARM64 execution, Windows CE address translation and compatible video texture uploads. These changes apply automatically. Shenmue should use **Per Pixel**. The first visit to a scene can still stutter, and Sega Rally 2 still runs below 60 FPS in the test race.

### Performance on the original RG DS

We tested the 0.3.3 candidate against 0.3.2 on BananaOS 0.8.0 with sound, the VMU dashboard, 1× resolution and no frame skipping. These are averages from specific save states. The public package removes the benchmark instrumentation.

| Scene | FPS 0.3.2 → 0.3.3 | Measured benefit |
|---|---:|---:|
| DOA2 Per Triangle | 59.90 → 59.95 | **10.7% less CPU time per frame** |
| DOA2 Per Pixel | 32.31 → 50.13 | +55.2% FPS |
| Shenmue notebook | 21.02 → 29.94 | +42.5% FPS |
| Shenmue intro | 28.72 → 29.71 | +3.5% FPS |
| Crazy Taxi | 59.95 → 59.99 | **6.2% less CPU time per frame** |
| Sonic Adventure 2 | 59.90 → 59.90 | **7.0% less CPU time per frame** |
| Resident Evil 3 movie | 53.91 → 59.93 | +11.2% FPS |
| Sega Rally 2 Full MMU | 29.27 → 48.03 | +64.1% FPS |

In the three scenes already near 60 FPS, EasyCast used less CPU time to deliver each frame. GPU utilization stayed similar. We did not measure battery life.

[All 26 runs with CPU, GPU and memory](docs/BENCHMARKS.md) · [What worked, what regressed and why](https://github.com/artmanul7/easycast/blob/v0.3.3/docs/EXPERIMENTS.md)

### Install or update

- Open **BananaOS Store → EasyCast** or **Settings → About → Check for updates** in EasyCast. Quit and reopen after updating. For manual installation place [Install-EasyCast.sh](https://github.com/artmanul7/easycast/releases/download/v0.3.3/Install-EasyCast.sh) in `/data/store/tiles` and launch it from Apps with Wi-Fi connected.
- Existing saves, VMUs, mappings and preferences stay in `/data/banana/easycast/userdata`. Back up this folder before upgrading. Keep an in-game VMU save too. A separate experimental profile stays separate.
- On fresh installs **Settings → Video → Show FPS Counter** and **Settings → Controls → Swap D-Pad and analog stick** are off. Updates retain your choices. The dashboard still has its own FPS display. [Settings → Duo](https://github.com/artmanul7/easycast/blob/v0.3.3/docs/DUO.md) controls the companion, brightness and screen assignment.
- The BananaOS launcher now includes relevant log details on its error screen. Please check photos for personal information before sending a report.

### Hardware checks

Requires aarch64 and a compatible `7.2.7-banana` kernel. Physical testing used RG DS, including loading a previous state and saving and reloading slot 2 with the final package. RG DS Plus has two 1024×768 displays, bottom touch only and 1 GB of shared RAM. We checked installation and update behavior on PC models of both systems. Gameplay and peak memory on a physical Plus still need confirmation.

Thank you to everyone in the **BananaOS community**, our testers, bug reporters and the developers of Flycast and its forks. Your saves, feedback and time on real hardware made these comparisons possible. Please share reproducible issues or ideas in [Issues](https://github.com/artmanul7/easycast/issues).



## 0.3.2

- Add [Settings → Duo](docs/DUO.md) for a VMU dashboard, VMU-only mode, panel selection, brightness and themes on RG DS and RG DS Plus.
- Support touchscreen controls, Hold and Toggle fast-forward, save and load confirmations, progress messages, and a charging indicator.
- Improve first-launch display detection, save-state loading and D-pad scrolling. Add menu-only Nintendo buttons, Back to save settings and a current hotkey list.
- Add an on-screen keyboard for RetroAchievements with touch, controller navigation and symbols.
- Thank you to the community and all the testers who shared feedback and checked fixes on both handhelds.

## 0.3.1

- Add an Exit button to the game list that closes EasyCast and returns to BananaOS.
- Show a controls guide once at first launch and keep it available under Settings → Controls.

Dead or Alive 2 heavy fight is the main speed test (frames per second on the RG DS Plus, native 640x480).

## 0.3.0
- Fix occasional CHD boot failures where EasyCast could report that `1ST_READ.BIN` was missing. Boot reads and asynchronous disc prefetching now share the same disc lock.
- Thanks to [@Medard22](https://github.com/Medard22) for reporting the failures and testing the fix on an RG DS Plus ([issue #2](https://github.com/artmanul7/easycast/issues/2)).
- Includes the 640x480 Vulkan panel support for the standard RG DS from 0.2.9.

## 0.2.9
- The Vulkan DRM presenter accepts the 640x480 panel mode on the Anbernic RG DS alongside the 1024x768 mode on the RG DS Plus.
- Thanks to [@RockwellShah](https://github.com/RockwellShah) for the fix and for testing Vulkan on the RG DS with a patched 0.2.8 binary ([PR #3](https://github.com/artmanul7/easycast/pull/3)).

## 0.2.8 (first public release)
- GPU powers down between frames (Mali `power_policy` `coarse_demand`): 1 to 5% less power, same FPS
- Screen brightness of the game panel: Settings → Video and Select + Up / Down
- Only the "Swap D-Pad and analog stick" option stays (the "D-Pad also moves the stick" option was removed)
- Installer from GitHub, updates in Settings → About, compatibility check by kernel version

## 0.2.7
- Translated SH4 code keeps the conditional jump flag in a register (no measurable change, kept as cleaner code)

## 0.2.6
- Vulkan buffers stay mapped: 2 to 3% less time uploading vertices

## 0.2.5
- No repeated pipeline, texture set or constants sent to the driver between polygons (Crazy Taxi faster)

## 0.2.4
- Controls: swap D-Pad and analog stick
- Per-pixel transparency: opaque geometry drawn once without shadow volumes (GPU 12 to 14% less busy in Shenmue)
- Cheaper checks of the wait-loop fast-forward

## 0.2.3
- Disc read-ahead, prebuilt GPU pipelines per game (fewer stutters on loading), "GD-ROM Fast Loading" checkbox

## 0.2.2
- Savestates written in the background, shared texture descriptors (render thread 11 to 13% less busy), stutter log

## 0.2.1
- Two more kinds of game wait loops fast-forwarded: SH4 thread 20 points less busy, Crazy Taxi no longer overheats

## 0.2.0
- The emulator chooses the GPU clock from the measured GPU time (200 to 800 MHz)

## 0.1.9
- Fast-forward of the Dreamcast SDK frame wait loop (Dead or Alive 2, GTA 2)

## 0.1.8
- Profile guided build (PGO)

## 0.1.7
- Cheaper sound thread, threads pinned to cores

## 0.1.6
- Sound chip (AICA) in its own thread: Dead or Alive 2 about 52 → 59 FPS

## 0.1.5 and earlier
- Standalone Flycast 2.7 with the Arm Mali Vulkan driver, asynchronous page flip on the top screen:
  Dead or Alive 2 about 30 (OpenGL ES) → 47 (Vulkan) → 52 FPS (asynchronous flip)
