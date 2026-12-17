# Technical notes

For people who want to port EasyCast, ship it in an OS image, or reuse parts of it.

## How the Mali Vulkan driver is used on BananaOS

BananaOS runs the open source Panfrost driver (Mesa) for everything. Panfrost on the Mali G52 (Bifrost) is fine for
2D and older systems, but Flycast needs a fast Vulkan driver. EasyCast therefore switches drivers only for the time a
game runs (`runtime/<version>/run.py`):

1. `rmmod panfrost`
2. `insmod mali_kbase.ko` (the Arm kernel driver from [ROCKNIX/mali_kbase](https://github.com/ROCKNIX/mali_kbase),
   commit 39da994, built for the BananaOS kernel 7.2.7-banana; source in the release assets)
3. GPU devfreq governor `performance` (the emulator then sets `max_freq` itself), `power_policy` = `coarse_demand`
4. start Flycast with the Arm userspace driver `libmali` g29p1 (Vulkan 1.1) from `runtime/<version>/lib`
   (`VK_ICD_FILENAMES` points to the bundled `mali.json`, `LD_LIBRARY_PATH` to `lib`)
5. after Flycast exits: GPU `max_freq` back to the top, `rmmod mali_kbase`, `modprobe panfrost`

Nothing in the OS is replaced on disk. The module must be built for exactly the running kernel; the launcher compares
the module's `vermagic` with `uname -r` (`compat.py`).

## Two screens

Choose the game panel in **Settings → Duo**. The Vulkan presenter passes DMA buffers to DRM/KMS and handles page flips on a separate thread. The companion uses a second display controller on the same DRM device. It can start without a previous framebuffer and retries briefly if the controller is still starting. See `core/rend/vulkan/duo_drm.h` and [the Duo guide](DUO.md).

A confirmed swap returns exit code 75. The launcher restores the panel state and restarts the emulator in the library within the same GPU driver session. The launcher also restores panel power and any brightness it controlled on final exit. Disabling the companion requests display blanking. Physical panel power savings have not been measured.

## Environment switches

The following runtime controls remain available. Set variables in the tile script before
`exec python3 ...run.py`. Value `0` switches a feature off unless noted.

| Variable | Default | What |
|---|---|---|
| `EASYCAST_ASYNC_PRESENT` | 1 (set by the tile) | page flip from its own thread |
| `EASYCAST_AICA_THREAD` | on | sound chip in its own thread |
| `EASYCAST_AICA_WAKE` | 24 | sound thread wake batch (samples) |
| `EASYCAST_IDLE` | on | fast-forward of the games' wait loops |
| `EASYCAST_JCOND_REG` | on | jump condition kept in a register in translated code |
| `EASYCAST_GPU_DVFS` | on | the emulator chooses the GPU clock |
| `EASYCAST_GPU_POLICY` | coarse_demand | Mali `power_policy` (launcher); `always_on` = GPU never sleeps |
| `EASYCAST_PERSIST_MAP` | on | Vulkan buffers stay mapped |
| `EASYCAST_MAIN_CACHED` | off | `1` = per-frame buffers in cached memory (slower on this Mali) |
| `EASYCAST_SHARE_DESC` | on | shared texture descriptors |
| `EASYCAST_PIPE_CACHE` | on | prebuilt pipelines per game (`data/flycast/easycast-pipes-*`) |
| `EASYCAST_DISC_PREFETCH` | on | disc read-ahead |
| `EASYCAST_ASYNC_SAVE` | on | savestates written in the background |
| `EASYCAST_PIN` | `Flycast-emu=3;Flycast-rend=0-2;Flycast-aica=1` | thread to core pinning |
## Diagnostics in 0.3.3

The release keeps startup, exit and error diagnostics. When a session fails, the launcher can show the error code, hardware, available memory at exit and relevant log excerpts. Failure summaries can include a game title or path. Check for private details before sharing a photo.

Production builds exclude the periodic CPU and GPU reports, timeline, hitch dumps and block map. The Vulkan timestamps and fence waits still drive the Mali clock controller. See [measurements](BENCHMARKS.md) and [implementation notes](EXPERIMENTS.md) for profiling builds and limits.

## Files

| Path | What |
|---|---|
| `/data/banana/easycast/current` | version the EasyCast tile starts |
| `/data/banana/easycast/runtime/<version>/` | emulator, drivers, scripts |
| `/data/banana/easycast/userdata/config/flycast/emu.cfg` | settings (per-game sections like `[CD1]`) |
| `/data/banana/easycast/userdata/data/flycast/` | savestates, VMU saves, pipeline caches |
| `/data/banana/easycast/userdata/logs/` | run logs |
| `/data/roms/dreamcast/` | games |
| `/data/bios/dc/` | optional original BIOS (`dc_boot.bin`, `dc_flash.bin`) |

## Troubleshooting

- **"Select Vulkan rendering" on start.** After a Vulkan failure Flycast saves OpenGL as the renderer. Set
  `pvr.rend = 4` (or `5` for per-pixel) in `emu.cfg`.
- **Black screen or the GPU module does not load.** Read the newest `userdata/logs/run-*.log`. Usually the kernel
  differs from the one the module was built for.
- **Error 133 ("Verify Failed ... bm_AddBlock" in the log) while a game loads.** Seen in Grandia II with
  GD-ROM Fast Loading on. Switch it off (Settings → Advanced → Other), or use it only per game.
- **Short stutters the first time a scene appears.** The GPU pipelines of that game are built once and then cached.
- **Slower after a few minutes in heavy games.** The chip reached 70 °C and the system lowered the CPU clock.
