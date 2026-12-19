# EasyCast changes for Flycast review

[Discussion #2678](https://github.com/flyinghead/flycast/discussions/2678#discussioncomment-20497371) · [Measured scenes](https://github.com/artmanul7/easycast/blob/5b5982c1a944b2e35f7f189901ffd47ee6c14c28/docs/BENCHMARKS.md) · [26 run summaries](https://github.com/artmanul7/easycast/blob/5b5982c1a944b2e35f7f189901ffd47ee6c14c28/docs/rgds-033.csv) · [Experiments and rejected variants](https://github.com/artmanul7/easycast/blob/5b5982c1a944b2e35f7f189901ffd47ee6c14c28/docs/EXPERIMENTS.md) · [Earlier work on RG DS Plus](https://github.com/artmanul7/easycast/blob/5b5982c1a944b2e35f7f189901ffd47ee6c14c28/docs/DEVELOPMENT.md)

## Two small changes on Flycast dev

Each of these commits has [the same unmodified Flycast parent](https://github.com/flyinghead/flycast/tree/a7babb31b3558cb91df46790f6817ee513aeef85). They can be reviewed or tried independently. No BananaOS code is required.

| Change | Evidence and trade-off |
| --- | --- |
| [Reuse the texture command pool](https://github.com/artmanul7/easycast/commit/6ea8b81a2116c4164cb719e9edd9dcb8a9500444) · [PR #2680](https://github.com/flyinghead/flycast/pull/2680) | [Standalone A/B check and results](https://github.com/artmanul7/easycast/tree/f094ec8b44d7c80cad3350f2349b0c93623484e6/pool-check). Allows a driver to keep pool storage. Check retained memory and frame-time tails. |
| [Stable binary insertion in Vulkan Per Pixel](https://github.com/artmanul7/easycast/commit/cd84951cc5a6f7301f0cc245e1ceca8b7d974d58) | One function. Find an upper bound by depth and polygon index, then shift the local indices. This reduces dependent key reads for some deep lists. Short or already ordered lists can do more work. [CPU check](check_order.py) · [Retroid samples](binary-insertion.csv) |

### Reproduce the checks

Use a normal Git clone, Python 3 and a C++17 compiler (on Windows, run from a Visual Studio x64 developer prompt). Inspect the scripts before running them. They extract code from pinned commits and compile it in a temporary directory. No games, BIOS or GPU are needed for these two checks.

```sh
git clone --branch research/easycast-033 https://github.com/artmanul7/easycast.git
cd easycast
git fetch origin perf/oit-binary-insertion
git fetch origin tag v0.3.3
python3 docs/upstream/check_order.py
python3 docs/upstream/check_yuv.py
```

- **Order.** The C++ harness extracts both GLSL function bodies and supplies mock buffers and sort keys. Parent and candidate matched an independent stable sort of the visited prefix in 210,000 cases, including empty and over-limit lists, signed zero, repeated keys, infinities and seven caps from 1 to 64. This assumes ordered depths. NaNs break total ordering and are outside the check. All 12 Flycast Vulkan shader tests passed on Windows x64, including final shader compilation (targeted MSVC build, DX9 and the unrelated HTTP test excluded). Hardware timing and rendered pixels on this exact dev patch remain open.
- **Video.** The second harness extracts the release converter, the generic conversion formula and the two row scans. Both lanes matched across all 16,777,216 possible 8-bit Y/U/V triples each. 187,284 row ranges passed, including unchanged frames and edits to opposite edges. This checks arithmetic and bounds only. Image lifetime, barriers and asynchronous updates still need device tests.

**Historical K-only sample.** In EasyCast Trace 18, Shenmue intro, Per Pixel, frames 1411–1492 on a Retroid Pocket Duo Lite, mean main-pass time at a sampled 600 MHz fell from 46.401 ms (3 runs) to 43.010 ms (2 runs). At 745 MHz the means were 39.346 and 36.652 ms (2 vs 1). The CSV includes all eight runs, the longer window (frames 151–1492 for GPU timing, 150–1500 for FPS) and clock ranges. A is linear insertion and K is binary insertion. Frame pacing and VSync were on, volume zero, no frame skipping. Sparse frequency samples and a short stressful interval limit the inference. Do not extrapolate these figures to a full game or to Flycast dev.

## Source map for the rest of the work

The following links split our [0.3.2 base](https://github.com/artmanul7/easycast/tree/8c3e356d00ce91783b99f54ee502d7f00fbcc484) into **review steps**. Each link shows the delta from the previous step. Some steps depend on earlier code and switches. Intermediate trees were reconstructed for reading and were not individually built. Use the two dev commits above for independent upstream checks.

At [the last code step](https://github.com/artmanul7/easycast/commit/19fed70813a8b7a322b607e1d22ebc2bee448b93), all 26 core paths touched by the series match the [0.3.3 release](https://github.com/artmanul7/easycast/tree/b6ae933549ea1b6d91a37a828fe60f971552a838) byte for byte, including Git modes. The CMake change only extracts Android PGO. Packaging, platform UI, runtime diagnostics and unrelated release changes are omitted. No profile, ROM, save or SDK material is included in these changes.

### Vulkan

| Commit | What to inspect |
| --- | --- |
| [K · insertion](https://github.com/artmanul7/easycast/commit/997ea7621b55dfcd763917069c9b6bfcae5f71bf) | Generic sorted prefix. The dev adaptation above removes the experiment switch. |
| [V · visible layers](https://github.com/artmanul7/easycast/commit/5907f21b3f72c227cd465e370d902f4f13dbe233) | [Eligibility](https://github.com/artmanul7/easycast/blob/b6ae933549ea1b6d91a37a828fe60f971552a838/core/rend/vulkan/oit/oit_drawer.cpp#L283-L296) and [list pruning](https://github.com/artmanul7/easycast/blob/b6ae933549ea1b6d91a37a828fe60f971552a838/core/rend/vulkan/oit/oit_shaders.cpp#L511-L576). Only discard covered contributions when the blend and accumulation rules permit it. Count visited nodes even if discarded. |
| [S · direct blend](https://github.com/artmanul7/easycast/commit/095c9da2341fa7edff22ca0ccbe2ad7973eb89ac) | Reuse that guard. Check shadowed RGB, alpha and clamping against the general path. |
| [J · screen rectangle](https://github.com/artmanul7/easycast/commit/eee498f152ff483e0db4a9c8c1faec02d6a3a60d) | [Coverage and capacity checks](https://github.com/artmanul7/easycast/blob/b6ae933549ea1b6d91a37a828fe60f971552a838/core/rend/vulkan/oit/oit_drawer.cpp#L359-L430). Reserve the first 640 × 480 slots for one eligible rectangle. Other fragments still use the counter. This shortcut is resolution-specific. |
| [Ordered tail](https://github.com/artmanul7/easycast/commit/dfe81025f345b4a6d41aa4d1a29b01847b8809d1) | Append when the new key belongs at the end of the visible list. Validate equal keys and a new opaque tail. |
| [Texture pool](https://github.com/artmanul7/easycast/commit/f027bb7cba1990304d3b070af7667b8a02ed15d1) | Fork counterpart to #2680. The fence wait still precedes reuse. |
| [Fast Depth](https://github.com/artmanul7/easycast/commit/2bc82dedaeb745dcbfebdd9c7c7559d7a3239c87) | [Flycastrophe #44, idea credited to nodosumi](https://github.com/Helaas/Flycastrophe/pull/44). Vulkan adaptation changes both depth math and viewport range. Restricted to eligible Dreamcast Per Pixel sessions with D32S8, native depth interpolation off and Windows CE excluded. Precision, RTT and intersecting polygons need special attention. |
| [OIT switches](https://github.com/artmanul7/easycast/commit/19fed70813a8b7a322b607e1d22ebc2bee448b93) | Release-only configuration guard. Part of the reconstruction, no speed claim. |

### ARM64 and Full MMU

| Commit | What to inspect |
| --- | --- |
| [Linux and Android aliases](https://github.com/artmanul7/easycast/commit/9196e1cc90535b4d8276ac0367db32c5b321190b) | 4 GiB of virtual address space. Review fault routing, page protection, alias coherence and the fallback if reservation fails. |
| [ARM64 emitter and integer state](https://github.com/artmanul7/easycast/commit/629cc3e82a1bb146268b9368bdab75dad459eda8) | Companion to the mapping. Check the [save and reload boundary](https://github.com/artmanul7/easycast/blob/b6ae933549ea1b6d91a37a828fe60f971552a838/core/rec-ARM64/rec_arm64.cpp#L1683-L1723), R0–R15, T, runtime calls, exceptions, platform ABI and non-MMU fallback. Includes a canonical FTRV helper extraction. |
| [Cycles, FR, scheduler and slow paths](https://github.com/artmanul7/easycast/commit/2d3a64636657be2cc7ab22738c12ce5d9c6387ff) | [Flycastrophe #40](https://github.com/Helaas/Flycastrophe/pull/40) and Deadcast inspired this group. Check cycle accounting, floating-point bank changes, store queues and helper calls together. Paired FP transfers were dropped. |
| [Full MMU mapping metadata](https://github.com/artmanul7/easycast/commit/1ccdf1dec38bfdac477fed6e6afa02f6c7f15198) | Translation lifetime, flush and store queue reuse. Review together with the dispatch code below. |
| [Full MMU JIT consumer](https://github.com/artmanul7/easycast/commit/536d9c8a81236650e431c8c2f2edabe5c86f5731) | Related paths share generated stubs and live register assumptions. Follow the individual functions below. |
| [Android ARM64 PGO](https://github.com/artmanul7/easycast/commit/b1540d485db763c7fbc8be3ca0031cdded9ff8b6) | [Flycastrophe #25](https://github.com/Helaas/Flycastrophe/pull/25). Optional build input. Retrain on the target build and measure held-out scenes. |

**Windows CE review order**

1. [Instruction lookup and cache fill](https://github.com/artmanul7/easycast/blob/b6ae933549ea1b6d91a37a828fe60f971552a838/core/rec-ARM64/rec_arm64.cpp#L87-L105) and [invalidation](https://github.com/artmanul7/easycast/blob/b6ae933549ea1b6d91a37a828fe60f971552a838/core/hw/sh4/modules/fastmmu.cpp#L89-L106). Test ASID switches, TLB replacement, mixed page sizes, protection and exception return.
2. [Fixed targets on the same page](https://github.com/artmanul7/easycast/blob/b6ae933549ea1b6d91a37a828fe60f971552a838/core/rec-ARM64/rec_arm64.cpp#L1424-L1455). This was the most promising individual step in our Sega Rally 2 work. Check odd addresses, temporary blocks, cross-page exits and interrupt handling.
3. [Dynamic lookup](https://github.com/artmanul7/easycast/blob/b6ae933549ea1b6d91a37a828fe60f971552a838/core/rec-ARM64/rec_arm64.cpp#L1390-L1421). A 256-entry cache of mappings checks the tag and generation. It does not store a compiled block pointer. Test code invalidation separately.
4. [Data hits and fallback](https://github.com/artmanul7/easycast/blob/b6ae933549ea1b6d91a37a828fe60f971552a838/core/rec-ARM64/rec_arm64.cpp#L2238-L2262). Preserve the guest address and delay-slot PC on misses. Check write protection, dirty faults and MMIO.
5. [Register policy](https://github.com/artmanul7/easycast/blob/b6ae933549ea1b6d91a37a828fe60f971552a838/core/rec-ARM64/rec_arm64.cpp#L1775-L1787) and [store queue lookup](https://github.com/artmanul7/easycast/blob/b6ae933549ea1b6d91a37a828fe60f971552a838/core/hw/sh4/modules/fastmmu.cpp#L315-L350). Full MMU stays enabled. Check save/load, exceptions and both queues. One game is insufficient coverage.

### Video texture uploads

[Changed rows and direct staging](https://github.com/artmanul7/easycast/commit/0fbceac68f0e9649528ce24c5a1cf188cc6eccd8) · [Row comparison](https://github.com/artmanul7/easycast/blob/b6ae933549ea1b6d91a37a828fe60f971552a838/core/rend/vulkan/texture.cpp#L532-L570) · [Conversion and image copy](https://github.com/artmanul7/easycast/blob/b6ae933549ea1b6d91a37a828fe60f971552a838/core/rend/vulkan/texture.cpp#L572-L604). Related work: [Deadcast](https://github.com/tyrannotorus/emulator-dreamcast-deadcast/commit/ff68543516ea08d9e35c12c4db7c0c89e92af725) and [Flycast #2491](https://github.com/flyinghead/flycast/issues/2491).

The guest still decodes the movie. Compare a bounded snapshot of linear YUV422, skip identical frames and convert the changed row span into staging. The snapshot and GPU copy remain. Test first uploads, pitch changes, slot reuse, texture dumping and fallback, especially the last row. RE3 is the measured movie. Reports about other games remain unverified.

## Device results and counterexamples

These compare **EasyCast 0.3.2 and the instrumented 0.3.3 candidate**, combining many changes. They cannot establish a gain from one commit or a speedup over upstream. RG DS, BananaOS 0.8.0, bundled Arm Vulkan, 1×, sound on, no frame skipping. The [full report](https://github.com/artmanul7/easycast/blob/5b5982c1a944b2e35f7f189901ffd47ee6c14c28/docs/BENCHMARKS.md) includes CPU, GPU, long gaps, RAM and run lengths.

| Scene | FPS before → after | Additional observation |
| --- | --- | --- |
| DOA2 Per Triangle | 59.90 → 59.95 | CPU time per frame fell 10.7% |
| DOA2 Per Pixel | 32.31 → 50.13 | GPU remained busy |
| Shenmue notebook | 21.02 → 29.94 | Check page turns and darkening |
| Shenmue intro | 28.72 → 29.71 | Gaps over 50 ms fell from 45 to 5.5 per measured minute |
| Crazy Taxi | 59.95 → 59.99 | CPU time per frame fell 6.2% |
| Sonic Adventure 2 | 59.90 → 59.90 | CPU time per frame fell 7.0% |
| Resident Evil 3 movie | 53.91 → 59.93 | Inspect motion, color and audio |
| Sega Rally 2 Full MMU | 29.27 → 48.03 | Still below full speed |

For a port, change one thing against its parent. Use identical compiler options, driver, warmed cache, frame cap and save. Alternate runs, log clocks and temperature, check frame-time tails, audio underruns and memory as well as mean FPS. Use Shenmue Per Pixel through the late intro (past 45 seconds) and notebook. Repeat with other blend modes, resolutions and non-Windows CE games. Track low-memory devices separately.

[What failed or remains inconclusive](https://github.com/artmanul7/easycast/blob/5b5982c1a944b2e35f7f189901ffd47ee6c14c28/docs/EXPERIMENTS.md#what-we-excluded-or-deferred) includes alternate resolve, prefetch, synchronization, shader prebuild, FP transfers, parallel work, NEON, YUV workers, drivers and allocation experiments. A faster isolated operation can still hurt pacing or use more memory. The [earlier Plus notes](https://github.com/artmanul7/easycast/blob/5b5982c1a944b2e35f7f189901ffd47ee6c14c28/docs/DEVELOPMENT.md) cover AICA threading, presentation, idle loops, GPU clocks and other platform work. Keep those observations separate from the RG DS results above.

Thanks to the Flycast maintainers, fork authors, BananaOS community and testers. AI tools assisted with code, reconstruction, tests and documentation.
