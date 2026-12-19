# EasyCast through 0.3.2 · small changes for Flycast review

[Discussion #2678](https://github.com/flyinghead/flycast/discussions/2678#discussioncomment-20497371) · [Later work, 0.3.2 to 0.3.3](https://github.com/artmanul7/easycast/tree/0851a9ba2faf4f8f96bb17e59450e58b6857cb78/docs/upstream) · [Recalculate the tables](summary.py)

**Start with [the independent RZIP patch on Flycast dev](https://github.com/artmanul7/easycast/commit/6c3fb468879f0a414c9ab0e990c944016b324d6f).** It includes regression tests. The 18 links below are older EasyCast source changes organized for inspection. You can review any diff without installing the fork.

## Whole snapshot reads

The writer already emits independent zlib streams. For a full read of at least 4 MiB with 1 MiB blocks, the caller reads the file in order and inflates every third block. Two temporary workers handle the other blocks. Each lane owns its input until completion and writes to a separate destination range. File I/O stays on the caller. Existing writes, file format and streaming reads are unchanged.

The [parent](https://github.com/flyinghead/flycast/tree/a7babb31b3558cb91df46790f6817ee513aeef85) requires explicit worker startup, unlike the fork. The patch also checks seekability before attempting parallel reads. Workers join before a retry. Short interior blocks require rewinding and falling back to the sequential reader. This can duplicate work. Budget roughly **3 MiB additional compressed buffers**, thread stacks and zlib state. The original chunk buffer remains allocated. Measure peak memory and thread creation cost on low-memory devices. [Flycast #2415](https://github.com/flyinghead/flycast/pull/2415) addresses a separate allocation-limit issue in the existing reader. This performance patch does not resolve it.

| Median duration | Control | Candidate | Sample |
| --- | ---: | ---: | --- |
| [Flycast dev synthetic read](read.csv) | 12.0835 ms | 4.9190 ms | 44 measured reads per build |
| [Earlier DOA2 state, read and inflate](doa2.csv) | 63.04 ms | 25.15 ms | 9 manual-slot load operations per build on PC |
| [Same earlier test, GUI load call](doa2.csv) | 121 ms | 84 ms | Same 18 loads, including restore and restart |

The first result is new. Windows x64, Ryzen 7 7800X3D, MSVC Release, in-memory RZIP, 28 MiB + 137 synthetic bytes, deliberately compressible. The timer wraps `RZipFile::Read` only. It includes worker setup and teardown. Each run checked all bytes. Eight launches in ABBA BAAB order. Iterations 0 and 1 of 13 were warmup in each launch. The measurements within a process are correlated. No disk, game or preview is involved.

The other rows are historical EasyCast 0.3.2 development measurements recomputed from load markers in two PC logs. Excluded the initial automatic load from each log. The GUI timer ends on return from emulator startup, before measuring any displayed frame. Other load-path changes were present. Neither result predicts the speed on a handheld.

### Check the dev patch

1. Fetch `perf/rzip-snapshot-read` from [the fork](https://github.com/artmanul7/easycast). Use a test build with `ENABLE_CTEST=ON`. Run the test binary with `--gtest_filter=RZipTest.*:WorkerThreadTest.*`.
2. All seven tests passed locally. Coverage includes an exact threshold, an uneven tail, the older 32-bit size field, partial reads, short interior blocks and a truncated final stream. The local build disabled DX9 and excluded the unrelated HTTP test. Only this test subset was run on the final commit.
3. To repeat the optional timing, append [timing.inc](timing.inc) to `tests/src/RZipTest.cpp` **in a disposable checkout**. Keep the same test file and CMake registration on both sides. For the control, use only the parent's `core/archive/rzip.cpp`. Build both with identical options and run `--gtest_filter=RZipTest.SyntheticTiming`. Output is iteration and elapsed microseconds. The timing fixture is separate from the PR.
4. For a device check, use copies of a normal save and an older one. Compare first visible frame, load errors and memory across repeated loads, including storage without seeking. Still open on the dev patch. No BIOS, game or save files are distributed.

## Review diffs

Reconstructed from [EasyCast v0.3.2](https://github.com/artmanul7/easycast/tree/8c3e356d00ce91783b99f54ee502d7f00fbcc484) on [Flycast v2.7](https://github.com/flyinghead/flycast/tree/5aa091fde632fb332c8d8c34e280d62dc951954c). Each commit shows the difference from the preceding step. The numbering groups related code, not release dates. At the [last code step](https://github.com/artmanul7/easycast/commit/abf0f4c85808ef95f2965ec458f779343bb4503e), 47 of 50 changed files have the same Git blob IDs as v0.3.2. Only selected hunks were taken from `audiostream.cpp`, `gldraw.cpp` and `gles.cpp`.

**These are reading aids.** The series omits unrelated integration, including UI, platform setup and some diagnostic headers. It is not a build target or a set of independently applicable dev patches. For a working baseline use the linked release. The only fresh dev port in this batch is the RZIP commit above.

| Diff | What to check before porting |
| --- | --- |
| [01 · Background savestate writes](https://github.com/artmanul7/easycast/commit/854acd2a48595de3c3e6c2c5a50b48f326fee090) | Serialize at a safe point, queue compression and file writes. Check pending loads, same-slot overwrites, close errors, shutdown and memory held by a pending snapshot. PNG capture still needs separate attention. |
| [02 · Parallel RZIP reads](https://github.com/artmanul7/easycast/commit/0be4ff742661642cd15e0c0a9259917d08f384f4) | The historical implementation. Use the dev version above for current worker semantics. |
| [03 · Threaded AICA](https://github.com/artmanul7/easycast/commit/57f8d4aa8e01ee504b44ae012f7967b772322780) | Bounded lag and catch-up on access. Check interrupts, DSP, pauses, teardown, CD audio, save/load and deterministic modes. Read with 04. |
| [04 · Disc read-ahead and serialization](https://github.com/artmanul7/easycast/commit/ce5c3f9cfda289ca651d39c5bf26980d1302a0cf) | Preserve subchannel data and emulated timing. Stress mixed CDDA and SH4 reads, CHD, disc changes, worker shutdown and track boundaries. The detached worker requires lifetime review. |
| [05 · SH4 scheduler](https://github.com/artmanul7/easycast/commit/32f49d2dfadd7435ee5e81f921d82d416cf2d2ac) | Avoid a full scan if a later deadline changes. Check ties, cancellation, wraparound and callbacks during dispatch. |
| [06 · Recognized SH4 waits](https://github.com/artmanul7/easycast/commit/14cd1bc44703ef6c5baacfc425c6fa2547f9436d) | Narrow loop recognizers and scheduler integration. Check interrupts, counter writes, debugging and false positives. The [fork skips this path with MMU enabled](https://github.com/artmanul7/easycast/blob/8c3e356d00ce91783b99f54ee502d7f00fbcc484/core/hw/sh4/dyna/easycast_idle.h#L275). |
| [07 · ARM64 vector operations](https://github.com/artmanul7/easycast/commit/6d261d3ca2f773044bd5bd48341dea6e6a8d888e) | FIPR, FTRV and immediates. Compare aliasing, precision, exceptional values and helpers. |
| [08 · ARM64 branches and writeback](https://github.com/artmanul7/easycast/commit/4b7e30dbdfea0ecbda92268e46df9156ef933ea5) | Check paired stores, register liveness, conditional exits and relinking. |
| [09 · Direct addressing and memory stubs](https://github.com/artmanul7/easycast/commit/32e371dfc00b242ec1da4b052ac9c66b9324e7dd) | Review address preservation, fault recovery, patched slot lengths, sign extension, store queues and MMU. |
| [10 · PVR vertex and strip processing](https://github.com/artmanul7/easycast/commit/e5379e28908bac9b12c30127d712aa5ff99e8ea2) | Check clipping, equal depth, special floats, degenerate strips and the ARM64 vector conversion path. |
| [11 · GLES state](https://github.com/artmanul7/easycast/commit/0ca6de0bba4a3599ec31a4af44b0abaa15406ba6) | Cache anisotropy and update uniforms lazily. Test program switches, texture reuse, RTT and a screen pass in the same frame. |
| [12 · Texture descriptor reuse](https://github.com/artmanul7/easycast/commit/17edffb6d7375580ad8660fc4b4a6ee022af1e15) | Reuse only within an eligible frame. Include sampler and image view identity. Respect Naomi 2 inputs and descriptor pool resets. |
| [13 · Pipeline prebuild](https://github.com/artmanul7/easycast/commit/5ef58633ff3f091e7d7397ec761b0daf089c9899) | Remember per-game combinations. Check invalidation, shader changes and startup latency. Work can move to the first pipeline miss. |
| [14 · Persistent mappings and scratch reuse](https://github.com/artmanul7/easycast/commit/b061281ab2b179fe94f7d5e2521d0f731b1453cd) | Check memory coherence, in-flight buffers and flush ranges. A separate CPU-cached memory experiment was left off by default. |
| [15 · Repeated draw state](https://github.com/artmanul7/easycast/commit/ca85868c476a4458bf8a59216d1e2c73f78be13a) | Skip redundant pipeline binds and push updates. Invalidate at command and list boundaries. |
| [16 · Per Pixel ColorPre](https://github.com/artmanul7/easycast/commit/f1127a657a2941379f4e9a81b3cf601c6b1e1bef) | [Guard and draw order](https://github.com/artmanul7/easycast/blob/8c3e356d00ce91783b99f54ee502d7f00fbcc484/core/rend/vulkan/oit/oit_drawer.cpp#L434-L472). Single screen pass without opaque modifier volumes. Draw opaque and punch-through color **and depth** in the first subpass. Keep the original route for RTT, multiple passes and shadows. This diff also contains fork-only experimental switches. |
| [17 · Asynchronous DRM presentation](https://github.com/artmanul7/easycast/commit/0e328c3db02733fc053981b3e1a674902e5bf74c) | Worker only. Read with [the presenter](https://github.com/artmanul7/easycast/blob/8c3e356d00ce91783b99f54ee502d7f00fbcc484/core/rend/vulkan/drm_presenter.h) and [the Vulkan call sites](https://github.com/artmanul7/easycast/blob/8c3e356d00ce91783b99f54ee502d7f00fbcc484/core/rend/vulkan/vulkan_context.cpp#L1046-L1130). Verify fence ownership and completion of page flips before image reuse. |
| [18 · Mali clock policy and timestamps](https://github.com/artmanul7/easycast/commit/abf0f4c85808ef95f2965ec458f779343bb4503e) | Platform research. Driver reporting, permissions and thermal policy vary. Do not copy device clock settings into a general build. |

Related implementations worth checking together: Flycastrophe [threaded audio](https://github.com/Helaas/Flycastrophe/pull/3), [unload fix](https://github.com/Helaas/Flycastrophe/pull/7), [sector read lock](https://github.com/Helaas/Flycastrophe/pull/12) and [guest idle waits](https://github.com/Helaas/Flycastrophe/pull/27). They are useful comparisons for correctness and lifecycle hazards. The figures below come from EasyCast.

## Historical measurements rechecked

All handheld numbers below come from the earlier BananaOS test bench. **They are not comparisons against current Flycast.** Limited repeat counts, thermal state, asynchronous submission and differences between version packages constrain attribution. The historical notes identify an RG DS Plus. The exported timings alone do not independently establish the model, RAM or display mode.

| DOA2 test | Baseline → candidate | How to read it |
| --- | --- | --- |
| 0.1.3 and 0.1.4 [early version runs](early-aba.csv) | 48.07 → 48.85 and 48.78 → 49.11 frames/s | A/B/A, one candidate between two controls per series. Small differences. |
| Presentation, synchronous → asynchronous | 48.47 → 52.37 presents/s | Two controls and one candidate, same binary. A fourth run changed frame swapping and is excluded. |
| Audio, 0.1.5 → 0.1.6, Per Triangle | 51.82 → 59.29 presents/s | Four runs per build. AICA moved to a worker. |
| Audio, same versions, Per Pixel | 44.13 → 48.43 presents/s | Two runs per build. Considerable control variation. |
| Wait detection, 0.1.9, heavy fight | 55.85 → 59.90 presents/s | One disabled run vs two enabled runs of the same build. |
| Wait detection, 0.1.9, regular fight | 93.80% → 84.78% of one core on the emulation thread | About 9.02 percentage points. Presentation went from 58.49 to 60.05/s. This excludes the sound and render threads. |

**Method.** [24 timeline windows](handheld.csv). Count render-thread `present_end` events in each recorded window and divide by elapsed time. Checked the totals against the archived per-run summaries. Take the unweighted mean of run rates. A completed present call does not prove a distinct physical scanout or correct audio. Thread percentages come from the archived counters. Group numbers identify equal binary or configuration hashes within this table. Config 1 is the regular path, 2 changes delayed swapping and 3 uses Per Pixel. The eight wait-loop rows include two older 0.1.8 references, excluded from the same-build comparison. Earlier A/B/A rows use a separate emulator counter, summing frames and milliseconds after dropping the first interval. Their metric is distinct.

**What could not be substantiated.** The [nine retained profiles](profiles.csv) for Crazy Taxi, Sonic Adventure 2 and Jet Set Radio show render-thread sample counts in 0.2.2 / 0.2.1 / 0.2.2 order. They do not establish equal work per frame. We therefore do not assign an isolated percentage to descriptor reuse. The original per-frame timings for the early Shenmue ColorPre claim were unavailable. Do not quote the old percentage as remeasured. An earlier attempt to simply skip depth rendering broke translucent occlusion. Check the late intro and notebook in Per Pixel and retain the correct depth attachment. Subgroup aggregation also showed flicker in the original trials. No new visual or handheld tests were performed for this review.

### Recompute

Download the five CSV files and [summary.py](summary.py) into one directory and run `python3 summary.py`. The script needs only the Python standard library. The exports contain counters, timings and anonymous build groups. Raw traces, device identifiers, private paths, profiles with addresses and game data are omitted.

Thanks to flyinghead, Flycast contributors, the fork authors, BananaOS community and testers. AI tools assisted with implementation, reconstruction, tests and documentation.
