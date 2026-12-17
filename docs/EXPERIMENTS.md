# EasyCast engineering log · 0.3.2 to 0.3.3

[RG DS results and method](BENCHMARKS.md) · [Raw run summaries](rgds-033.csv) · [Earlier work on RG DS Plus](DEVELOPMENT.md) · [Source changes](https://github.com/artmanul7/easycast/compare/v0.3.2...v0.3.3)

The numbered builds below were internal checkpoints. The public BananaOS release combines the selected CPU, graphics and video work. Android experiments helped choose algorithms, but their performance belongs to those devices. Percentages from different rows cannot be added.

## What shipped and why

### 0.3.2.1 · Order-independent transparency

In [the Vulkan resolve shader](../core/rend/vulkan/oit/oit_shaders.cpp) binary search finds the insertion point for a fragment. Preserve the order of equal depths. Skip covered contributions only when the blend rules allow it. Use a direct expression for supported alpha blending and the original logic for other blend modes. For eligible screen-covering rectangles the shader can assign fragment addresses directly, saving contention on a shared counter.

Use the notebook and the late opening of Shenmue together. One stresses a full-screen overlay, the other reveals missing textures and shadow problems. Per Triangle is a useful control in DOA2. Keep Shenmue in Per Pixel.

### 0.3.2.2 · CPU and Vulkan memory

Reset the [texture upload command pool](../core/rend/vulkan/commandpool.cpp) after the same fence wait while keeping pool storage for reuse. Freeing the storage every cycle increased driver work. On Retroid this change reduced CPU time per frame by 9.9% in DOA2 Per Triangle and 6.6% in Crazy Taxi at about 60 FPS.

The [Linux mapping](../core/linux/posix_vmem.cpp) reserves a 4 GiB virtual window for memory mirrors when supported. Aliases refer to existing physical pages. There is a fallback when the mapping cannot be established. The [ARM64 recompiler](../core/rec-ARM64/rec_arm64.cpp) keeps R0–R15 and T in host registers between eligible blocks. In the non-MMU experiment with both changes, emulation-thread time fell by 7.82% and process CPU time by 3.17% on Retroid. Total PSS rose by about 1 MiB. Check the memory map, invalidation and fallback before trying this in another emulator.

### 0.3.2.3 · Register allocation and depth

The normal ARM64 path keeps the cycle count and floating-point registers in host registers. Infrequent scheduler work moves out of the common instruction sequence. Store queue writes and already ordered translucent layers have shorter paths. Full MMU handles eligible privileged addresses and rare misses separately.

[Fast Depth](../core/rend/vulkan/oit/oit_renderer.cpp) is restricted to eligible Dreamcast Vulkan Per Pixel draws with D32SfloatS8Uint, Native Depth Interpolation off and no Windows CE. Per Triangle retains the regular path. The first prototype had a black game display with a working dashboard. Reproducing the same save with the feature disabled isolated the depth path. Correcting the reverse depth range, including render targets, restored the picture. Retroid tests found about +6% in the notebook and DOA2 Per Pixel. Keep both opaque and translucent scenes in regression tests.

Android builds also evaluated Clang PGO. The BananaOS build uses its own GCC toolchain and historical profile data. The Retroid 0.3.2.2 → 0.3.2.3 comparison retained 42 of 43 runs at 600 MHz GPU. The notebook gained 12.27%, DOA2 Per Pixel 5.64%, and the late opening of Shenmue 5.7%. Uncapped gains were 11.79% in DOA2 Per Triangle, 5.54% in Crazy Taxi and 4.63% in Sonic Adventure 2. These are package-level results.

### 0.3.2.4 · Windows CE and Full MMU

Sega Rally 2 exercises a different translation path. We kept Full MMU active. See [fastmmu.cpp](../core/hw/sh4/modules/fastmmu.cpp) and [rec_arm64.cpp](../core/rec-ARM64/rec_arm64.cpp). Preserve permissions, invalidation, address-space changes, exceptions and existing handlers on misses.

| Step | Retained behavior |
|---|---|
| 47–48 | Reuse the last valid instruction page and check the program counter inline. |
| 49 | Speed up fixed targets on the same page. This was the largest single gain in the series. |
| 50 | Cache instruction translations and validate them before reuse. An 8 KiB cache took the uncapped RG Rotate test from 97.60 to 105.45 FPS. |
| 51 | Shorten the path for common data reads and writes. Keep the slow translation path. |
| 52 | Hold integer registers, T and cycles across blocks and reuse eligible store queue mappings. Retain the previous floating-point behavior for Full MMU. |

For the combined check on RG Rotate, stock Arm Vulkan at 1× Per Triangle, we compared builds 46 and 53. Three runs per build and mode gave median uncapped throughput of 80.79 → 111.23 FPS (+37.7%). With sound and normal speed the result was 60.27 → 60.28 FPS and CPU cost fell from 21.89 to 18.51 ms per frame. This single game cannot represent every Windows CE title.

### 0.3.2.5 · Movie textures

The game decodes video on the emulated system. A host video codec would not automatically remove SH-4 work. We measured YUV traffic in the Resident Evil 3 cutscene and reduced work in [the texture cache](../core/rend/TexCache.cpp) and [Vulkan upload path](../core/rend/vulkan/texture.cpp).

1. Compare linear YUV422 rows. Upload from the first through the last changed row. An identical image needs no upload.
2. Convert into the Vulkan staging allocation, eliminating a temporary RGBA array and copy. A GPU copy into the image still occurs.
3. Restrict the path to eligible Per Triangle textures up to 512×256 with a pixel stride divisible by 16. Keep the general path for initial uploads, incompatible formats, texture replacements, dumping and unavailable slots.

Of 37 measurement windows on RG Rotate the selected pair of changes gave 182.23 → 196.45 uncapped FPS (+7.8%). Both versions were near 60 FPS with sound. Check colors, stale image edges and the bottom row in motion. Reports about Q*bert, Donald Duck and Soldier of Fortune motivated this work. We did not reproduce or verify those titles.

## What we excluded or deferred

| Experiment | Observation and decision |
|---|---|
| Android pacing, traces 1–7 | Removing frame pacing while keeping VSync reduced empty audio requests from 3 to 0, but long display intervals rose from 6.81% to 18.66%. Early submission also regressed from 2.84% to 12.95% in a warm comparison. Queue length and phase variants without matched controls are inconclusive. |
| Extra shadow pipeline prebuild, 8 | One render interval fell from 47.22 to 25.85 ms. Nearby maximum presentation time barely changed, 33.38 → 33.32 ms. Keep the existing per-game cache. Extra prebuild can move a stall to startup. |
| Late-frame compensation, 9 | Empty audio requests fell from 165 to 137, but the share of 32–35 ms intervals after frame 900 fell from 83.36% to 79.74%. |
| Alternative resolve, 10–12 | A variant inspired by [ParaLLEl-DC](https://github.com/libretro/parallel-dc/blob/c8a2ec8bde2148f990cbd80c246796189356703d/core/rend/vulkan/shaders/oit_resolve.glsl) looked correct but reduced Shenmue intro throughput from 28.62 to 24.81 FPS on Adreno 610 at 600 MHz. GPU time on frames 1411–1492 rose from 46.68 to 67.61 ms. This measured one adaptation only. |
| Prefetch and Android refresh hints | Data prefetch had no reliable CPU saving. Omitting the Android window hint merits a platform-specific test. Both remain outside the BananaOS package. |
| Short-list specialization, 28 | At 745 MHz the notebook improved from 22.62 to 23.09 FPS, but intervals at least 65.5 ms rose from 13.64% to 28.12%. Rejected in the combined build. |
| Direct rectangle indexing, 29 | Kept. In two matched notebook pairs at 745 MHz it improved 22.65 → 23.27 FPS and GPU time fell from 43.22 to 42.06 ms. A separate pair at 600 MHz also improved. |
| Sign test, direct loads and register changes, 36–39 | The sign-test variant failed selection. Shorter direct memory access saved roughly 0.02–1.44% process CPU time in the non-MMU experiment. The next variant shifted work between threads with inconsistent whole-process results. We chose the combined virtual-window approach. |
| Paired FP transfers, 42–43 | In 24 pairs, +0.16% FPS and +0.14% CPU time per frame. No repeatable win. Retain as an idea for other cores. |
| Parallel geometry, timer changes and additional translation cache, 45 | Parallel preparation and timer changes did not pass the smoothness and performance checks. The extra Full MMU cache added only about 1.1–1.3% in this version. We later measured the instruction and data paths independently. |
| Full MMU floating-point pinning, 52 | Kept the integer and store queue subset. No general case established for retaining the FP variant. |
| Manual NEON and a second conversion worker, 55 | The worker improved conversion throughput in isolation. Without manual NEON it changed whole-game performance from 193.28 to 192.15 FPS. Leave it out. Manual NEON still merits a separate RG DS study. |
| FTRV and FIPR, 56–57 | Early matrix loads cut isolated A55 FTRV time by 17%, yet on an A55-pinned SH-4 thread DOA2 gained 1.45% and RE3 lost 0.31%. FIPR executed 26.11 million times in DOA2 and zero times in the RE3 movie over 600 VBlanks. Removing register moves remains a hypothesis. |

## Other drivers and memory

On Android RG Rotate, stock Arm Vulkan, GLES and MaliSX2 each ran the notebook and the opening around 30 FPS at 1× in the measured scenes. GLES used less GPU memory in the notebook, about 174 versus 315 MiB, at higher CPU cost. JimVulkan PanVK ran poorly in the opening and was dropped. An attempted ZenithBlue run fell back to GLES and was excluded. Driver comparisons on this Android device do not predict Linux KMS performance.

In a separate 2× Shenmue experiment, reported GPU allocations were roughly 256 MiB with GLES, 384 MiB with Arm Vulkan and 415 MiB with MaliSX2. A 128 MiB transparency buffer could occupy a 256 MiB VMA block. A dedicated-allocation microtest reduced that block to 128 MiB. The game-level savings and impact on the 1 GB Plus remain unverified. The change is deferred. GPU YUV conversion also needs a measured end-to-end budget.

## Further reading

The experiments drew on [Flycast](https://github.com/flyinghead/flycast), [Flycastrophe ARM64 work](https://github.com/Helaas/Flycastrophe/pull/40), [PGO experiments](https://github.com/Helaas/Flycastrophe/pull/25), [idle-loop work](https://github.com/Helaas/Flycastrophe/pull/27), [Deadcast texture changes](https://github.com/tyrannotorus/emulator-dreamcast-deadcast/commit/ff68543516ea08d9e35c12c4db7c0c89e92af725) and the [Flycast YUV discussion](https://github.com/flyinghead/flycast/issues/2491). Results above are EasyCast measurements. Different renderers and machines require new controls.
