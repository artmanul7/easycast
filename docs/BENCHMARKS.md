# RG DS performance report · EasyCast 0.3.3

[All 26 runs as CSV](rgds-033.csv) · [Engineering decisions](EXPERIMENTS.md) · [Previous RG DS Plus work](DEVELOPMENT.md)

The largest gains in these scenes came from Full MMU in Sega Rally 2 and Per Pixel transparency in Dead or Alive 2 and Shenmue. At the 60 FPS ceiling, lower CPU time is the more useful signal. No scene showed a lower mean FPS beyond rounding. This short comparison cannot establish performance in every level, a long session or on another board.

## Same save, same settings

**A** is the [published 0.3.2](https://github.com/artmanul7/easycast/tree/v0.3.2). **B** is the instrumented build of 0.3.3 from internal revision 0.3.2.5. The public package disables the benchmark tools and starts with the game FPS overlay off. The performance figures come from the instrumented builds. The final package was checked separately using an existing DOA2 state, saving and reloading the second slot on RG DS.

- Anbernic RG DS, 3 GB, BananaOS 0.8.0, kernel 7.2.7-banana, two 640×480 panels, Mali-G52, bundled Arm Vulkan, 1×. Game on top, VMU dashboard below, sound at 60, VSync and asynchronous presentation on, automatic and manual frame skipping off. Per Pixel used 32 layers and a 128 MiB fragment buffer.
- Six local games and eight save states. The operator checked all scenes visually, including both DOA2 modes, the late Shenmue intro and turning notebook pages. Each timed run restored a copy of the same state and played without input. Both versions used separate profiles with matching settings. The files and settings were checked locally. No games, BIOS images, personal logs or states are distributed.
- Each scene ran A → B → A. Runs 25 and 26 repeat B for the intro and DOA2 Per Triangle with a populated cache. We retained the first runs as well. Short launches lasted 31 seconds after the load marker, the intro 67 seconds. The five-second warmup and incomplete intervals were excluded. The common whole intervals left 20–25 seconds per short scene and about 60 seconds for the intro. Each run exited normally and restored the display driver.
- We averaged the runs of each version per scene. FPS uses the sum of emulator frames divided by accumulated sample time. CPU is process time as a percentage of all four cores. GPU is busy time divided by busy plus idle time in the Mali driver. Vulkan timing covers the main screen pass. Values in the last column count gaps over 50 ms between successful presents per measured window.

| Scene | Seconds | FPS A → B | Change | CPU % | GPU % | Vulkan ms | Gaps >50 ms |
|---|---:|---:|---:|---:|---:|---:|---:|
|DOA2 Per Triangle|20|59.90 → 59.95|+0.1%|44.5 → 39.8|76.9 → 76.7|12.62 → 12.51|0.0 → 0.0|
|DOA2 Per Pixel|20|32.31 → 50.13|+55.2%|25.6 → 35.5|98.9 → 98.2|30.25 → 20.46|3.0 → 2.0|
|Shenmue notebook|20|21.02 → 29.94|+42.5%|20.2 → 22.7|99.4 → 81.8|48.01 → 27.44|22.0 → 4.0|
|Shenmue intro|60|28.72 → 29.71|+3.5%|20.4 → 20.6|62.4 → 46.4|20.98 → 15.39|45.0 → 5.5|
|Crazy Taxi|20|59.95 → 59.99|+0.1%|34.9 → 32.8|62.5 → 62.4|10.22 → 10.20|0.0 → 0.0|
|Sonic Adventure 2|20|59.90 → 59.90|0.0%|35.3 → 32.8|73.9 → 73.5|11.69 → 11.62|0.0 → 0.0|
|Resident Evil 3 movie|25|53.91 → 59.93|+11.2%|30.8 → 26.9|31.5 → 34.3|4.40 → 4.24|0.0 → 0.0|
|Sega Rally 2 Full MMU|25|29.27 → 48.03|+64.1%|29.6 → 32.7|24.2 → 44.3|6.85 → 7.79|4.5 → 1.0|

The final two columns measure different things. A faster GPU pass can still coincide with a long gap while the CPU waits. In the Per Pixel fight the GPU stayed near full utilization and completed many more frames. In the notebook it reached the game's 30 FPS target and needed less GPU time. In the RE3 movie the counter describes emulator output, not the encoded movie rate. A separate audio underrun counter was unavailable on this board.

## CPU savings at the 60 FPS ceiling

The games below kept the same output rate to within 0.1 FPS. At that ceiling, CPU time to deliver a frame is a more useful comparison than the change in FPS.

| Scene | CPU utilization across four cores | CPU ms per frame | Less CPU time per frame |
|---|---:|---:|---:|
| DOA2 Per Triangle | 44.5% → 39.8% | 29.72 → 26.53 | 10.7% |
| Crazy Taxi | 34.9% → 32.8% | 23.27 → 21.84 | 6.2% |
| Sonic Adventure 2 | 35.3% → 32.8% | 23.54 → 21.91 | 7.0% |

CPU time is summed across the emulator's threads. It can exceed the 16.7 ms wall-clock frame interval. We divide the process CPU seconds per second by output FPS for each run, then compare version means using unrounded values. These short scenes show lower CPU demand. Energy consumption, battery life and long-session temperatures need separate measurements.

## Shenmue and the long frame

| Per Pixel intro | First pass 0.3.2 | Repeat 0.3.2 | First pass 0.3.3 | Repeat 0.3.3 |
|---|---:|---:|---:|---:|
| Early gap around 5–7 s | 1157 ms | 1136 ms | 1152 ms | 1152 ms |
| Gap above 150 ms around 29–30 s | 394 ms | none | 374 ms | none |
| Pipeline preparation inside that gap | 268 ms | — | 254 ms | — |
| Gaps over 50 ms in the last four windows, about 45–65 s | 34 | 35 | 0 | 0 |

The first run compiled 14 pipelines during the middle hitch in both versions. The repeat is consistent with cache reuse. It does not explain the much earlier pause, which persisted without pipeline compilation. The earliest runs also differed in disk cache warmth. If reproducing this test, keep cold and warm runs, and watch beyond 45 seconds. The 30 FPS average alone hides the difference.

## Memory

| Peak or minimum in MiB | 0.3.2 | 0.3.3 |
|---|---:|---:|
| Process RSS peak | 487.0 | 491.3 |
| Sampled PSS peak | 172.5 | 173.1 |
| GPU pages peak | 306.3 | 304.3 |
| Whole system, MemTotal minus MemAvailable | 673.2 | 679.3 |
| Minimum MemAvailable | 2312.7 | 2306.6 |

Peaks include startup and state loading and may occur at different times. **Do not add GPU pages to RSS.** Shared mappings and driver allocations can overlap. MemTotal was 2985.9 MiB with no swap. System pressure rose by about 6 MiB at peak in this sample. That difference is small relative to run-to-run variation. There was no steady decline in available memory between launches. This is a series of fresh processes, not a long-running leak test.

**RG DS Plus has 1 GB shared with the OS and two larger displays.** A passing installation test cannot predict free memory there. Check available memory at startup, state restores, scene transitions, repeated loads and long sessions. Correlate any termination with kernel evidence. Exit status alone does not establish an out-of-memory kill.

## Reproducing and reading the CSV

Run from Apps so BananaOS releases the displays. Use a fixed save, no input, the same sound and video settings and matched thermals. Record the emulated VBlank rate separately from output FPS. Compare CPU cost per frame as well as total load. At different speeds the same number of seconds can cover different game content. One or two runs per version are useful for finding large effects and inadequate for ranking sub-percent changes.

The CSV uses `-` for missing values. The first two runs have no hardware GPU samples. For the first scene only the repeat of each version contributes hardware GPU utilization. CPU samples came from process ticks, RAM from process high-water marks and system availability, GPU from driver counters. CPU and GPU windows began five seconds after load. The emulator's own five-second bins can differ slightly at the boundaries. GPU allocation figures refer to the whole Mali device. CPU and GPU MHz are sampled averages, temperature is the peak of the sampled thermal zone in °C, and memory is in MiB. `gt34`, `gt50` and `gt100` count presentation intervals above each threshold. `worst_stall_ms` uses the separate screen-pass stall detector. Neither timer measures physical scanout.

For a local diagnostic build, add `-DEASYCAST_BENCH_TOOLS=1` to C++ compiler flags and rebuild. Use only a local scratch location for traces. Keep development dumps private, since they can contain game memory. The public build omits the capture tools.
