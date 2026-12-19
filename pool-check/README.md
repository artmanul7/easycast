# Vulkan texture command pool · review kit

The [one-commit Flycast change](https://github.com/artmanul7/easycast/commit/6ea8b81a2116c4164cb719e9edd9dcb8a9500444) is the parent of this test-only branch. The PR contains just the renderer change. This directory supplies a local reproduction without games, BIOS images, handheld-specific display code or frame capture.

## Run on a PC

Use a Vulkan SDK with Vulkan-Hpp and the Khronos validation layer, Python 3 and a C++17 compiler. From an x64 Visual Studio developer prompt on Windows:

```bat
git clone --depth 1 -b bench/vulkan-texture-pool https://github.com/artmanul7/easycast.git flycast-pool-check
cd flycast-pool-check\pool-check
python prepare.py
cl /nologo /std:c++17 /EHsc /O2 /I"%VULKAN_SDK%\Include" pool.cpp /link /LIBPATH:"%VULKAN_SDK%\Lib" vulkan-1.lib
set VK_LAYER_VALIDATE_SYNC=1
pool.exe
set VK_LAYER_VALIDATE_SYNC=
pool.exe timing
```

On Linux the equivalent build command after generating the include is `c++ -O2 -std=c++17 pool.cpp -lvulkan -o pool`. I tested the Windows commands. Use a disposable checkout. No submodules are required for this isolated test.

`prepare.py` takes the CommandPool class and method definitions from the checkout. The harness supplies a small Vulkan context, graphics queue and interface types in place of the rest of the emulator. It submits real command buffers. It exercises the two reset paths in the same binary. A calls the default BeginFrame() with RELEASE_RESOURCES. B passes empty reset flags as in the patch. Both use the same fence wait, reset, submission and cleanup code. This checks the pool, not the whole renderer.

Each submission records 64 small buffer updates into a 4 KiB coherent buffer. Two slots rotate, each with a separate fence. The harness checks every word after the fence wait and checks the final outstanding writes after termination. Validation mode also exercises aborted frames, immediate waits, teardown and reinitialization. A mismatch or validation warning/error during the test causes a nonzero exit. Expect the final line to report the number of devices and zero issues. The timing mode skips validation and the extra abort/wait cases.

## Desktop measurements

Windows x64, MSVC 19.44, Vulkan SDK 1.4.363.0, NVIDIA GeForce RTX 5070 Ti (617.42) and AMD Radeon integrated graphics (24.30.36). Validation and readback passed on both. For timing, three A–B–B–A series, 100 warmup iterations then 2,500 samples per block. [All 24 blocks](desktop.csv). Each entry below is the median of six block statistics. All times are microseconds.

| GPU | Median BeginFrame A → B | p99 BeginFrame A → B | Mean loop A → B |
|---|---:|---:|---:|
| NVIDIA | 1.2 → 0.7 | 169.6 → 158.45 | 111.12 → 112.19 |
| AMD | 111.3 → 0.8 | 512.4 → 3.25 | 366.68 → 93.99 |

BeginFrame includes waiting for the previous submission. The loop includes recording, submission, host readback and final drain. Neither column isolates the Vulkan API call or predicts game FPS. The NVIDIA loop ranges overlap. The AMD result is specific to this synthetic workload and driver.

## Earlier handheld experiment

[Retroid measurements](retroid.csv) come from an earlier EasyCast 0.3.2.1 diagnostic build on a Retroid Pocket Duo Lite, Adreno 610, Android. Both modes ran in one APK. D used the release flag and R omitted it only during per-frame texture uploads. Vulkan Per Triangle, dashboard on, Oboe volume 0, VSync and frame pacing on, automatic frame skipping off. Each run restored the same local game state for its scene, warmed up for 300 frames and measured 420 frames. Two valid runs per mode per scene, reversing the order. The first Sonic pair had skips and is included with valid=0. No recording or game assets are included.

| Scene | Process CPU ms/frame D → R | Internal p99 ms D → R | PSS change |
|---|---:|---:|---:|
| DOA2 | 24.51 → 22.08 | 28.58 → 29.61 | +3.25 MiB |
| Crazy Taxi | 22.39 → 20.90 | 28.30 → 29.03 | +0.75 MiB |
| Sonic Adventure 2 | 21.73 → 20.70 | 30.61 → 30.31 | +4.10 MiB |

The columns in the CSV include GPU MHz, skipped frames, emulator FPS, process CPU ms per frame, pool reset ms, internal frame interval p99 in ms, and PSS in MiB sampled after the window. Emulation was near 60 FPS. Higher p99 in two scenes and slightly higher memory use warrant follow-up. Those results are from EasyCast. They are not measurements of Flycast dev.

## Suggested game-level review

Compare the PR commit and its direct parent with identical compiler settings, Vulkan and game state. Start with DOA2 or Crazy Taxi at 1× Per Triangle. Use the same input-free interval, warm each build first and repeat in reverse order. Record CPU time per frame, PSS or RSS, GPU clock and frame-time tails. Also check custom texture preloading, Per Pixel, changing games and repeated reloads over a longer session for retained memory. Please report the driver version and any regressions.

AI tools helped prepare the code and analysis.