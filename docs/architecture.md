# Architecture

Code map of techlauncher as it is on `main` at commit 950808d ("Merge ps2-264-large-icons"). All paths are relative to the repository root. `file:line` references point at that commit. Ticket comment numbers (`C690`) are comment ids on Windshift ticket PS2-264.

## Build targets

Defined in `ps2.yaml` (built with ps2build, LLVM toolchain).

| Target | Type | Sources | Notes |
|---|---|---|---|
| `monitor` | IOP module (IRX) | `iop/monitor/*.c` | Imports listed in `iop/monitor/imports.lst`; links `bdm` for `bdm_RegisterCallback`. |
| `launcher` | EE program, packed (`pack: true`) | `src/*.cpp`, `src/{Assets,Core,Launch,Motion,Platform,Gs,Storage,Ui}/*.cpp` | C++20, `-fno-exceptions -fno-rtti -Wall -Wextra -fdata-sections -fno-threadsafe-statics`. Libraries: `cdvd`, `pad`, `patches`, `elf-loader2`. Embedded IRX: see [IOP module loading order](#iop-module-loading-order). |

`iop/monitor` is also on the EE include path so that `src/` shares `Protocol.h` with the IOP module.

Other folders:

| Folder | Content |
|---|---|
| `hosttest/` | Host (PC) unit tests of the pure modules. See [Host tests](#host-tests). |
| `tools/make_font_atlas.py` | Writes `src/Assets/Font*.cpp` (4-bit glyph atlases from IBM Plex Sans and the button symbols). Run from the project folder: `python -P tools/make_font_atlas.py`. |
| `tools/make_blue_noise.py` | Writes `src/Assets/BlueNoise.cpp` (64x64 void-and-cluster blue-noise matrix, ranks 0 to 4095). |
| `assets/fonts/ibm-plex-sans/` | Source TTF files and licence of the UI font. |
| `docs/` | These documents. |

## Layers

Each concept is one header and one source file. There are no C++20 modules (ps2build has no module support). Namespaces match the folder names.

| Folder | Namespace | Owns | Depends on |
|---|---|---|---|
| `src/Core` | `Core` | Containers and helpers without hardware access: `FixedString`, `EditBuffer`, `SlotPool`, `SpscRing`, `MoveItem`, `Crc32`, `Hash` (FNV-1a, case-insensitive), `ByteSize`, `Log` (printf plus newline), `Types` (`u8`..`u64`, `i8`..`i64`, `usize`). | nothing |
| `src/Platform` | `Platform` | EE kernel and IOP access: threads, locks, events, vblank, pad, IOP reset and module loads, SIF RPC broker, clock, power off, ELF exec, boot timer, input script. | Core |
| `src/Gs` | `Gs` | Video modes, display start and switch, VIF1/GIF DMA, the draw list, VRAM textures, fonts, dithering. | Core, Platform |
| `src/Storage` | `Storage` | Devices, the storage worker thread, the EE side of the IOP monitor, listings, file operations, app discovery and cache, config file, settings, pins, icon file parsing. | Core, Platform, Gs (types only), Launch (ELF check) |
| `src/Motion` | `Motion` | Field clock, timelines, tweens, CSS cubic-bezier curves, motion tokens, Reduced motion mode, activity notes for the frame gate. | Core |
| `src/Ui` | `Ui` | Shell, screens, overlays, widgets, backdrop, cubes, icon store and icon renderer. | all of the above |
| `src/Launch` | `Launch` | ELF header check, `.arg` sidecar arguments, the launch sequence. | Core, Platform, Gs, Storage |
| `src/Assets` | (data) | Generated font atlases and the blue-noise matrix. | Gs (`Font` type) |
| `src/Main.cpp` | - | Boot sequence and frame loop. | all |
| `iop/monitor` | C, IOP | Device presence state machine, folder listing server, card free-space query. | IOP kernel libraries |

There is no VU0/VU1 microcode and no scratchpad use in the tree. All geometry, including icon meshes, is transformed on the EE core and sent to the GS on PATH2 (`VIF1 DIRECT`).

## Two planes: orchestration and doers

techwritescode's rule for all code: each function is either an outline that calls named steps (orchestration), or a step that does one operation and has the side effects (doer). The two are kept apart by responsibility, not by file names such as `flow.cpp`/`steps.cpp`. In this repository the rule shows as follows.

| Plane | Where | Examples |
|---|---|---|
| Orchestration | Top-level loops and sequences that only call named steps. | `main` frame loop (`src/Main.cpp:151-221`); `RunWorker` tick (`src/Storage/Worker.cpp:66-91`); `UpdateShell` and `DrawShell` (`src/Ui/Shell.cpp:429`, `:458`); `Launch::StartProgram` (`src/Launch/Launch.cpp:31-46`); `Platform::ResetIop` (`src/Platform/Iop.cpp:80-96`). |
| Pure rules (no I/O, host-tested) | Decision functions and formats that take values and return values. | `ReplaceFlow` (safe replace stages), `SizeWait` (free-space wait), `SettingsMerge`, `SettingsText`, `ConfigText`, `AppCacheFormat`, `AppMerge`, `WalkRules`, `EntryOrder`, `Retry`, `PicturePosition`, `VideoMode` scaling, `VideoSelect`, `PadMapping`, `MonitorTable`, `BatchReader`, `IcnModel`, `IconSys`, `IconAsset`, `IconMesh`, `Motion/*`; IOP side `DeviceState.c`, `BatchPack.c`, `CardExports.c`. |
| Doers (side effects) | Functions that touch devices, the IOP, the GS or shared state. | `Storage/FileOps`, `TreeCopy`, `TreeDelete`, `ReplaceItem`, `TextFile`, `Monitor.cpp`, `Platform/Broker`, `Platform/Iop`, `Gs/Display`, `Gs/DrawList`, `Gs/Texture`; IOP side `Monitor.c`, `CardSpace.c`. |

A file that mixes the planes is split into a pure file and a doer file, for example `LaunchArgs.cpp` (parse) and `LaunchArgsFile.cpp` (read the sidecar file), `VolumeIdentity` and `VolumeIdentityRead`, `ConsoleInfo` and `ConsoleInfoText`, `HexRead` and `HexWindow`, `IconRead` and `IcnModel`/`IconAsset`.

## Threads

| Thread | Processor | Priority | Stack | Created at | Role |
|---|---|---|---|---|---|
| Frame thread (`main`) | EE | 30 (`FRAME_PRIORITY`, `src/Platform/Thread.h:10`) | program stack | program start | Input, UI state, drawing, display. Never waits for a device. |
| Storage worker | EE | 40 (`WORKER_PRIORITY`, `src/Platform/Thread.h:11`) | 64 KiB (`src/Storage/Worker.cpp:30`) | after the first frame is shown (`src/Main.cpp:213-217`) | All device work, 20 ms tick (`src/Storage/Worker.cpp:26`). |
| Card broker | EE | 35 (`WORKER_PRIORITY - 5`, `src/Platform/Broker.cpp:42`) | 16 KiB (`src/Storage/Monitor.cpp:64`) | `StartMonitor`, on the worker | Makes SIF RPC calls to `MONITOR_SERVER_CARDS` one at a time. |
| USB broker | EE | 35 | 16 KiB | `StartMonitor` | Same for `MONITOR_SERVER_USB`. |
| Vblank handler | EE interrupt | - | - | `StartVblankSignal` | `INTC_VBLANK_S` handler that signals a semaphore (`src/Platform/Vblank.cpp:38-47`). |
| Monitor card RPC thread | IOP | 48 (below the pad main thread, 46) | 0x2000 | monitor `_start` (`iop/monitor/Monitor.c:615-637`) | Serves the card RPC server. |
| Monitor USB RPC thread | IOP | 48 (below the pad main thread, 46) | 0x2000 | monitor `_start` | Serves the USB RPC server. |
| Card poll thread | IOP | 48 (below the pad main thread, 46) | 0x2000 | monitor `_start` | Probes mc0/mc1 and answers free-space requests. |
| USB poll thread | IOP | 48 (below the pad main thread, 46) | 0x2000 | monitor `_start` | Probes `mass:`. |

Rules between the EE threads:

| Rule | Where |
|---|---|
| The frame thread and the worker share one core. One-byte `volatile bool` flags are the handshake for pause, boot and resume. | `src/Storage/Worker.cpp:33-39` |
| Frame-to-worker requests and worker-to-frame results use single-producer single-consumer rings or a short `Platform::Lock`. Locks are never held during device I/O. | `src/Core/SpscRing.h`, `src/Platform/Lock.h:7` |
| File I/O binds to the IOP on its first call. Two threads making that first call together corrupt the bind, so `BindFileIo` opens `rom0:ROMVER` on the frame thread before any other thread starts. | `src/Platform/Iop.cpp:53-65` |
| A launch calls `PauseWorker`, which waits until the worker reaches `HoldWhilePaused` between two ticks. Long work checks `IsWorkerPauseRequested` at safe points. | `src/Storage/Worker.cpp:55-64`, `:111-117` |
| The pattern for every worker service: the frame thread calls `Request...` / `Update...` / `Take...`; the worker calls `Service...` once per tick. | e.g. `src/Storage/IconRead.h`, `src/Storage/Directory.h`, `src/Storage/LaunchCheck.h` |

Worker tick order (`src/Storage/Worker.cpp:72-90`):

| Step | Function | Frequency |
|---|---|---|
| 1 | `ServiceLateSize` (finish a free-space request that timed out) | every tick |
| 2 | `ServiceMonitor` (probe the MMCE slots, log state changes, refresh card free space) | every 50 ticks (1 s) |
| 3 | `Platform::ReadClock` | every 100 ticks (2 s) |
| 4 | `ServiceLaunchCheck` | every tick |
| 5 | `ServiceConfig` | every tick |
| 6 | `ServiceInputScript` | every tick |
| 7 | `ServiceAppDiscovery` (cache read, walks, cache write) | every tick |
| 8 | `ServiceListingRequest` (Files listings) | every tick |
| 9 | `ServiceFileOperation` (copy, move, delete, rename, new folder, paste) | every tick |
| 10 | `ServiceHexRead` | every tick |
| 11 | `ServiceIconRead` | every tick |
| 12 | `ServiceConsoleInfo` | every tick |
| 13 | `ServicePowerOff` | every tick |
| 14 | sleep 20 ms, then `HoldWhilePaused` | every tick |

Before the loop the worker runs `ReadRomRegion`, `Platform::StartClock` (CD/DVD library init, `sceCdInit`) and `LoadDeviceModules` (`src/Storage/Worker.cpp:68-70`).

## Boot sequence

### Boot arguments

Parsed by `Gs::ParseBootArguments` (`src/Gs/VideoSelect.cpp:11-39`). Any position after `argv[0]`; unknown arguments are ignored.

| Argument | Effect |
|---|---|
| `480i`, `576i`, `480p`, `720p`, `1080i` | Video mode for this run. The last mode name wins. The stored mode does not replace it. |
| `keep-iop` | No IOP reset (`Platform::KeepIop`): the modules of a network loader (ps2link, `host:`) stay. The storage worker does not start. Each boot stage prints a `Boot: <stage>` line and every 120th frame prints `Boot: frame N` (`src/Main.cpp:34-43`, `:186`). |
| `storage` | With `keep-iop`: the storage worker starts anyway, so the USB and card modules and the monitor load on top of the loader (`src/Main.cpp:216`). Used for console rig diagnostics (C713, C714). |

Held buttons at start choose a mode once (`HeldModeSelector`, `src/Gs/VideoSelect.cpp:60-79`): buttons are collected over the first 10 frames after the pad is ready; Triangle gives 480i, Square gives 576i on a PAL console and 480i otherwise (Square waits until the worker has read the ROM region). The default mode is 480i (`DEFAULT_VIDEO_MODE`, `src/Gs/VideoMode.h:94`; decision in C709).

### Order

| Step | Code | What happens |
|---|---|---|
| 1 | `Platform::StartBootTimer` (`src/Main.cpp:153`) | Reads the COP0 Count register as time 0. |
| 2 | `ParseBootArguments` (`src/Main.cpp:155`) | See above. |
| 3 | `StartVideo` (`src/Main.cpp:67-77`, `:159`) | Allocates the `DrawList`, `StartVif1` (DMAC, VIF1 and GIF to the SDK's start state), `StartDisplay` (GS reset, `SetGsCrt`, PMODE on, both buffers black). Video starts before the IOP reset so that a hang later still shows a picture state (C690). Milestone `GS_READY`. |
| 4 | `ShowStoredDisplay` (`src/Main.cpp:82-97`, `:160`) | Only for a program on `host:`: reads `launcher.cfg` in one read and applies the picture position and, without a mode argument, the stored mode. Must run before the IOP reset, which removes `host:` (`src/Storage/StoredVideo.h:7-11`). |
| 5 | `StartPlatform` (`src/Main.cpp:47-65`, `:162`) | `ResetIop` or `KeepIop`; milestone `IOP_RESET_DONE`; load `rom0:SIO2MAN` and `rom0:PADMAN`; set the frame thread priority; start the vblank signal; start the pad. |
| 6 | `Ui::LoadFonts`, `Ui::LoadBackdrop` (`src/Main.cpp:164-168`) | Upload font atlases; compute and upload the baked ground and metal bands. |
| 7 | `StartConfig`, `StartAppCache`, `StartInputScript` (`src/Main.cpp:170-172`) | Record file paths next to the program. No file is opened yet. |
| 8 | `StartShell` (`src/Main.cpp:176`) | Veil is black; the first screen is chosen later. |
| 9 | Frame loop (`src/Main.cpp:182-220`) | First drawn frame is shown; milestone `FIRST_FRAME`. |
| 10 | `Storage::StartWorker` (`src/Main.cpp:213-217`) | After the first frame is on screen, unless `keep-iop` without `storage`. |
| 11 | Worker start (`src/Storage/Worker.cpp:66-70`) | ROM region, CD/DVD library, then `LoadDeviceModules`. |
| 12 | Shell picks the first screen (`src/Ui/Shell.cpp:261-277`) | When the config is read, or after a timeout: Home if any pin exists, else Apps. The veil fades out. |

`ResetIop` (`src/Platform/Iop.cpp:80-96`): `SifInitRpc`, `SifIopReset("")` until accepted, `SifIopSync` until done, `SifInitRpc`, `SifLoadFileInit`, `BindFileIo`, then patches `sbv_patch_enable_lmb` (needed for `SifExecModuleBuffer`), `sbv_patch_fileio` (the IOP file service remove call otherwise also makes a folder) and `sbv_patch_disable_prefix_check` (needed by the ELF loader). `KeepIop` does the same without the reset.

### IOP module loading order

| Order | Module | Source | Loaded by | Thread |
|---|---|---|---|---|
| 1 | `sio2man` | embedded (SDK) | `LoadControllerModules` (`src/Platform/Iop.cpp:101-107`) | frame, before first frame |
| 2 | `padman` | embedded (SDK) | same | frame |
| 3 | `poweroff` | embedded | `LoadPowerModule`, from `LoadDeviceModules` (`src/Storage/Worker.cpp:44-59`) | worker, after first frame |
| 4 | `mcman` | embedded (SDK) | `LoadMemoryCardModules` | worker |
| 5 | `iomanx` | embedded | `LoadFileManagerModule`. Loads before the USB and MMCE modules (D74). | worker |
| 6 | `mmceman` | embedded (sdk-world) | `LoadMmceModule` | worker |
| 7 | `cdfs` | embedded | `LoadDiscModule` | worker |
| 8 | `usbd` | embedded | `LoadUsbModules` (`src/Platform/Iop.cpp:134-140`) | worker |
| 9 | `bdm` | embedded | same | worker |
| 10 | `bdmfs_fatfs` | embedded | same | worker |
| 11 | `usbmass_bd` | embedded | same | worker |
| 12 | `monitor` (`launcher_monitor`) | embedded | `LoadMonitorModule` via `StartMonitor` (`src/Storage/Monitor.cpp:362`) | worker |

If the controller modules fail, the pad stays off and the launcher still runs (`src/Main.cpp:59-60`). The modules stay on the IOP when the worker restarts after a failed launch (`src/Storage/Worker.cpp:41-51`).

### Boot milestones

`Platform::Milestone` (`src/Platform/BootTimeline.h`): `IOP_RESET_DONE`, `GS_READY`, `FIRST_FRAME`, `INPUT_READY`, `BOOT_DEVICE_READY`. `ReportBoot` prints one line per milestone once, when all are marked or after 20 s (`src/Platform/BootTimer.cpp:9`, `:48-53`). `BOOT_DEVICE_READY` is the device of `argv[0]` being readable, or worker boot for a program without a device (`src/Main.cpp:133-139`).

Measured values:

| Where | GS ready | First frame | Input ready | Boot device ready | Source |
|---|---|---|---|---|---|
| Real PS2, `keep-iop 480i` | 3 ms | 218 ms | 253 ms | not reached (no worker) | C711 |
| Real PS2, `keep-iop storage` | - | 233 ms | - | 369 ms | C713 |
| PCSX2, packed ELF | - | 322 to 324 ms | - | - | C676, C678, C691 |

## Frame loop

`src/Main.cpp:182-220`, one iteration per vertical blank at most.

| Step | Code |
|---|---|
| Advance the motion clock by the fields since the last loop | `Motion::Tick(Platform::TakeElapsedFields())` |
| Read the pad | `Platform::ReadPad` |
| Follow the video mode (held buttons, Settings request, stored setting) | `Gs::VideoFollower::Update`; buttons used for a mode choice are hidden from the UI |
| Update the UI | `Ui::UpdateShell` |
| Launch if the shell set `Launch` | `LaunchChosenProgram` |
| Decide whether to draw | `Ui::FrameDirty::NeedsDraw`: Home and Apps always draw; other screens draw on input, new worker data, running motion, then once per frame buffer (`src/Ui/FrameDirty.h:9-10`, `src/Platform/DirtyGate.h`) |
| Draw and show, or only wait for vblank | `DrawFrame` then `ShowFrame` (wait for VIF1/GIF idle, wait vblank, `ShowBuffer`) |

## Draw path

### UI space and video modes

The UI always draws in a 960x540 space (`UI_WIDTH`/`UI_HEIGHT`, `src/Gs/VideoMode.h:11-12`). `DrawList` scales positions to the frame buffer of the active mode in one place, `WriteFinePosition` (`src/Gs/DrawList.cpp:431-434`), with round-to-nearest `ScaleFine` (`src/Gs/VideoMode.cpp:60-65`). Positions carry 4 fraction bits (`SUBPIXELS = 16`).

Mode table `VIDEO_MODES` (`src/Gs/VideoMode.h:86-92`). Frame buffer format is PSMCT16S, two buffers (`BUFFER_COUNT = 2`).

| Mode | Interlaced | `SetGsCrt` mode | Buffer | DX, DY | DW, DH | MagH | Fields/s |
|---|---|---|---|---|---|---|---|
| 480i | yes | 0x02 | 640x448 | 652, 50 | 2560, 448 | 4 | 59.94 |
| 576i | yes | 0x03 | 640x512 | 680, 72 | 2560, 512 | 4 | 50 |
| 480p | no | 0x50 | 720x480 | 232, 35 | 1440, 480 | 2 | 59.94 |
| 720p | no | 0x52 | 640x720 | 306, 24 | 1280, 720 | 2 | 59.94 |
| 1080i | yes (frame mode, SMODE2 written after `SetGsCrt`) | 0x51 | 960x540 | 236, 38 | 1920, 1080 | 2 | 59.94 |

Position values come from gsKit's table, centred for each buffer size (`src/Gs/VideoMode.h:84-85`). Digital TV modes add the console board offset. The picture position setting moves the picture by up to 32 steps per axis (`PICTURE_STEPS_LIMIT`), one output pixel across and one visible line down; limits per mode come from `PictureLimitsOf` (`src/Gs/VideoMode.h:169-188`).

Only 1080i draws unscaled. In scaled modes textures use bilinear filtering; at 960x540 they use nearest (`DrawList::Filter`, `src/Gs/DrawList.cpp:436-439`).

### VRAM layout

| Range (pages of 8 KiB) | Use | Source |
|---|---|---|
| 0 to 269 | Two frame buffers, sized for the largest mode (1080i, 135 pages each), so no texture moves on a mode change | `TEXTURE_BASE_PAGE`, `src/Gs/VideoMode.h:115-116` |
| 270 onwards | Bump allocator, page aligned, never freed: font atlases (4-bit, shared CLUT), baked backdrop images, icon textures | `src/Gs/Texture.cpp:28-42` |

The GS has 512 pages. After fonts and backdrop 159 pages are free; the icon store takes at most 32 icon textures of 4 pages each and leaves 3 pages for other users (`src/Ui/IconStore.cpp:23-25`). The baked backdrop takes 52 pages (C613). Two 32-bit buffers at 960x540 were ruled out because they leave 2 pages free (C603, C608).

### DrawList

`Gs::DrawList` (`src/Gs/DrawList.h:72-173`) builds one DMA chain per frame for VIF1. Each segment is a DMA `CNT` tag, a VIF `DIRECT` code, a GIF tag (PACKED, A+D) and one quadword per register write. Capacity is 24,576 register writes plus segment headers (`REGISTER_CAPACITY`). When full, shapes are dropped and `Submit` logs "The draw list is full". `PRIM` and `RGBAQ` writes are skipped when the value repeats.

| Call | GS primitive |
|---|---|
| `FillRect` | sprite, snapped to whole buffer pixels |
| `FillQuad` | Gouraud triangle strip |
| `FillConvexPolygon`, `FillAlphaPolygon` | Gouraud triangle fan; `FillAlphaPolygon` clips on the EE first (`Gs/PolygonClip`) |
| `DrawTriangles` | triangle list, optional 16-bit texture modulated by vertex colour; 9 writes per triangle |
| `DrawLine`, `DrawOutline` | line or line strip, optional AA1 |
| `DrawImage` | textured sprite, DECAL, replaces pixels |
| `DrawText` | textured sprites from a 4-bit atlas, MODULATE, always blended |

`Begin` (`src/Gs/DrawList.cpp:83-115`) waits for the previous chain's DMA, then writes FRAME (PSMCT16S), ZBUF (Z writes masked), TEST, SCISSOR, XYOFFSET 0, PRMODECONT, COLCLAMP, ALPHA (source over destination by source alpha), DIMX, DTHE on, TEXFLUSH. `Submit` (`:306-319`) closes the chain with an `END` tag and a VIF `FLUSH`, writes back the data cache and starts VIF1 DMA without waiting. Every wait on DMA, VIF1 or GIF is bounded at 2 s (100 ms after a first stall); a stall logs the registers and fills the screen with magenta (`src/Gs/Stall.h`).

### Half-pixel UV rule

The GS samples a texture at the top-left corner of a pixel. Textured sprites therefore add half a target pixel, expressed in texels, to both UV ends (`WriteTexturedSprite`, `src/Gs/DrawList.cpp:415-429`; `HalfPixelInTexels`, `src/Gs/VideoMode.cpp:52-58`). Sprite edges are snapped to whole buffer pixels with at least one pixel for a non-empty span (`SnapSpan`, `src/Gs/VideoMode.cpp:40-50`). A sprite that stays inside its image clamps to the edge in scaled modes so the bilinear filter does not wrap (`src/Gs/DrawList.cpp:67-73`, `:263`). Before this rule, glyph bottoms bled in scaled modes on hardware (C730).

### 16-bit frame and dither

| Mechanism | Used for | Where |
|---|---|---|
| GS hardware ordered dither (DTHE with a 4x4 DIMX matrix) | All shapes drawn live; on by default after `Begin`, `SetDither(false)` turns it off | `src/Gs/DrawList.cpp:110-111`, `:271-275` |
| Baked chrome: computed at full precision, quantised to 15 bits with a 64x64 blue-noise matrix shifted per channel, uploaded as 16-bit textures, drawn with GS dither off | Ground and metal bands (`Ui/Backdrop`, `Ui/ChromeBake`) | `src/Gs/Dither.cpp:43`, `src/Assets/BlueNoise.cpp`, `src/Ui/Backdrop.h` |

A colour-set change recomputes the chrome (`ReloadBackdrop`), which takes a part of a second (`src/Ui/Appearance.h:5-8`). Alpha gradients over large areas band in the 16-bit frame; the corner vignette and Home scene gradients were found to show bands and moire on hardware (C729 and the comments before it).

### Shell draw order

`Ui::DrawShell` (`src/Ui/Shell.cpp:458-493`): background (backdrop, or ground + Home scene + bands on Home), top bar, current screen (Home, device rail plus Apps or Files, Settings), content dim, options menu, help overlay, confirm dialog, text entry, button strip, launch notice, operation readout and result, vignette, veil.

### Shell update order

`Ui::UpdateShell` (`src/Ui/Shell.cpp:429-456`): sync storage (config, app catalogue, pin details), icon store and icon clock, appearance (settings to colours, motion, icon animation, picture position), button map, refresh Files after an operation, hold the veil while waiting for the config, then input flows through text entry, confirm dialog, options menu and help overlay in that order; each open overlay takes the input. Then section change, current section update, launch scheduling, menu requests, dim, readout and launch notice.

## Launch sequence

| Step | Code |
|---|---|
| The user chooses a program; `BeginLaunch` covers the veil and asks the worker to check the ELF headers | `src/Ui/Shell.cpp:354-370`, `Storage::RequestLaunchCheck`, `Launch::CheckElf` |
| `FinishLaunch` waits for the veil and the check; a missing file shows the launch notice and marks the app missing | `src/Ui/Shell.cpp:372-394` |
| `Launch::StartProgram`: `PauseWorker` (worker stops file operations, cache write, flushes the config), read `<path>.arg`, stop pad, vblank and worker, show black, call `LoadELFFromFile` (elf-loader2) | `src/Launch/Launch.cpp:31-46` |
| If the loader returns, services restart and the shell resumes | `src/Launch/Launch.cpp`, `src/Main.cpp` |

Disc start. The path is the disc root `cdfs:/` (Home disc entry, or Cross on `SYSTEM.CNF` at the disc root in Files):

| Step | Code |
|---|---|
| The launch check reads `cdfs:/SYSTEM.CNF` (at most 1024 bytes). `BOOT2` gives a PS2 program; else `BOOT` gives a PS1 program. No program gives the notice `NO_DISC_PROGRAM`. | `src/Storage/LaunchCheck.cpp`, `src/Storage/DiscInfo.cpp`, `src/Launch/SystemCnf.cpp` |
| `StartDisc` stops the services as for an ELF. | `src/Launch/Launch.cpp` |
| `StartDiscProgram` resets the IOP to the ROM modules, calls `SifInitRpc` again, waits for the drive, then calls `LoadExecPS2(program)` for PS2 or `LoadExecPS2("rom0:PS1DRV", 1, {program})` for PS1. There is no way back. | `src/Platform/Exec.cpp` |

Do not start a disc while the launcher modules are on the IOP. With the disc and MMCE polls active, a PS1 start stopped on the console. Do not omit `SifInitRpc` after the reset: without it, the PS2 loader stops after it reads the ELF (`hardware-findings.md`).

Disc name. After the disc becomes readable, the worker reads `SYSTEM.CNF` once (`ServiceDiscInfo`) and Home shows the title ID, for example `SLUS-20062` from `cdrom0:\SLUS_200.62;1` (`TitleIdOf`). The disc does not contain the game name.

`.arg` sidecar: one argument per line, at most 12 arguments of 255 characters, file at most 4096 bytes; path plus arguments must fit the loader's 256-byte payload (`src/Launch/LaunchArgs.h:9-56`).

## EE-IOP protocol

Shared header: `iop/monitor/Protocol.h`. Both sides check sizes with static asserts.

### Devices and states

| Index | Device | Root | Watched by monitor |
|---|---|---|---|
| 0 | Memory card 1 | `mc0:/` | yes |
| 1 | Memory card 2 | `mc1:/` | yes |
| 2 | USB drive | `mass:/` | yes |
| 3 | MMCE 1 (SD card of an MMCE in slot 1) | `mmce0:/` | yes, probed only while memory card 1 is online |
| 4 | MMCE 2 | `mmce1:/` | yes, probed only while memory card 2 is online |
| 5 | Disc | `cdfs:/` | yes, in its own IOP thread; read only (`IsWritablePath` is false) |
| EE only | Host | `host:/` | no; ready if the program came from `host:` and `host:` still answers |

The device table is `src/Storage/Device.cpp`. The disc, MMCE and host rows show in the rail only while the device is ready.

`monitor_state`, shared with `Storage::DeviceState`: `ABSENT`, `PROBING`, `MOUNTING`, `READY`, `SLOW`, `UNRESPONSIVE`, `REMOVED`. `READY`, `SLOW` and `UNRESPONSIVE` are online; the slot `generation` increments on each online/offline change. An operation older than 2 s makes the device `SLOW`, older than 8 s `UNRESPONSIVE`; a detected but not openable USB device is retried 5 times in `MOUNTING` (`iop/monitor/DeviceState.h:5-7`, `iop/monitor/DeviceState.c:19-62`). Card probes use `getstat` on the root so they take no card file handle; status 0 or ENOENT means present, ENXIO/ENODEV/EFORMAT/11 mean missing, anything else is no observation (`iop/monitor/DeviceState.c:64-72`).

Poll rates (`iop/monitor/Monitor.c:29-33`): poll tick 250 ms; cards probed every 4 ticks (1 s) or at once on a size request; USB probed every 8 ticks (2 s), every tick while mounting or after a bdm connect callback. An MMCE root is probed at most 3 times after each arrival of its memory card. A device that has an operation running is not probed; the operation age is the observation instead.

Disc poll (`poll_disc`, `iop/monitor/Monitor.c`), every 250 ms in its own thread:

| Step | Rule |
| --- | --- |
| Steady type | `sceCdGetDiskType` must give the same type 4 polls in a row (about 1 s) before the monitor acts on it (`monitor_watch_disc`, `iop/monitor/DeviceState.c`). A spin-up can give another type for single polls. |
| Class | The type is published in the slot. A detecting type is ignored. A type that is not PS1 CD, PS2 CD or PS2 DVD makes the disc absent; DVD video shows but does not open (D70). |
| Ready | The monitor waits for `sceCdDiskReady(1)`, sets the media mode (`sceCdMmode`, CD or DVD), then probes `cdfs:/`. |
| Listings | Disc listings use the USB RPC server. |

### Status table

| Item | Value |
|---|---|
| Layout | `monitor_table`, 64 bytes: `sequence_head`, 3 x `monitor_slot` (16 bytes: state, size_phase, generation, free_kib, latency_ms, size_token), 2 reserved words, `sequence_tail` |
| Bind | EE sends `MONITOR_COMMAND_BIND_TABLE` with the physical address of a 64-byte aligned table (`src/Storage/Monitor.cpp:192-212`) |
| Write | IOP fills one slot, increments both sequence words, and sends the whole table with one SIF DMA under a semaphore (`iop/monitor/Monitor.c:140-188`) |
| Read | EE reads the uncached mirror word by word and accepts a copy only when head and tail match before, inside and after the copy; up to 8 attempts; otherwise the last complete snapshot is used (`src/Storage/MonitorTable.h:20-36`, `src/Storage/Monitor.cpp:152-162`) |

### RPC servers and brokers

| Server id | Serves |
|---|---|
| `0x4C500001` `MONITOR_SERVER_CARDS` | Table bind, card listings, close, free-space refresh |
| `0x4C500002` `MONITOR_SERVER_USB` | USB listings, close |

Request: `monitor_request`, 288 bytes (command, device, generation, cursor, table_address, size_token, path of 256 bytes). Reply: `monitor_batch`, 4096 bytes. Commands: `BIND_TABLE` 1, `LIST` 2, `CLOSE` 3, `REFRESH_SIZE` 4, `PROBE_MMCE` 5. Status: `OK` 0, `OPEN_FAILED` 1, `NOT_BOUND` 2, `BAD_REQUEST` 3.

`Platform::Broker` (`src/Platform/Broker.h`, `src/Platform/Broker.cpp`): one EE thread per server makes asynchronous `SifCallRpc` calls (`SIF_RPC_M_NOWAIT`) one at a time, with an alarm timeout built from 4 s alarm chunks. The storage code uses a 12 s timeout, longer than the monitor's 8 s `UNRESPONSIVE` limit (`src/Storage/Monitor.cpp:49-50`). A call that times out quarantines the broker: later calls return `UNAVAILABLE` until the late reply arrives.

### Listing batches

| Rule | Where |
|---|---|
| A listing request carries the folder path, a generation and a cursor (entries already received). | `iop/monitor/Protocol.h:64-79` |
| The IOP keeps one open folder per server. A request with the same path, generation and cursor continues it; otherwise it reopens and skips `cursor` entries. | `iop/monitor/Monitor.c:419-472` |
| One batch holds at most 64 entries and 4064 data bytes. Each entry is a 12-byte `monitor_entry` (size, year, month, day, flags, name length, hour, minute) followed by the name, zero-terminated, padded to 4 bytes. An entry that does not fit is kept for the next batch. | `iop/monitor/Monitor.c:27`, `:474-499`, `iop/monitor/BatchPack.c` |
| `.` and `..` are skipped. Card and USB `dirent` layouts differ; the monitor decodes both. Card times are console (Japan) time; the EE converts them. | `iop/monitor/Monitor.c:372-409` |
| The EE checks every length while reading a batch (`BatchReader`), drops a reply whose generation does not match, and publishes `PARTIAL` listings to the frame thread after each batch. A newer request or a launch pause stops an older read. | `src/Storage/BatchReader.h`, `src/Storage/Directory.cpp:86-89`, `:287-322` |
| `CLOSE` drops the open folder (`AbandonListing`). | `src/Storage/Monitor.cpp:516-536` |
| `host:` is listed with the C library on the EE, not through the monitor. | `src/Storage/Directory.cpp:204`, `:324-333` |

### Free-space (size) protocol

The card free space comes from two `mcman` exports (ordinals 38 and 39) looked up in the loaded library table; only `mcman` version 0x101 (`rom0:MCMAN` 1.1) is accepted (`iop/monitor/CardExports.h`, `iop/monitor/CardSpace.h`). These functions do not take the `mcman` I/O semaphore, so the EE must not use the card while the IOP reads the free space.

| Step | Side | Code |
|---|---|---|
| Every 10 `ServiceMonitor` calls (about 10 s) per readable card, or after a state change, the worker sends `REFRESH_SIZE` with a new non-zero token. The call returns at once. | EE | `src/Storage/Monitor.cpp:298-319` |
| The RPC thread stores the token and time and wakes the card poll thread. | IOP | `iop/monitor/Monitor.c:526-534` |
| The poll thread drops a request older than 1 s (`MONITOR_REFRESH_WINDOW_MS`). Otherwise it publishes `size_phase = STARTED` with the token, reads the free space if the card is `READY`, then publishes `DONE`. | IOP | `iop/monitor/Monitor.c:259-274`, `iop/monitor/DeviceState.c:98-129` |
| The worker polls the slot every 20 ms and does no card operation until its token shows `DONE`, the request did not start within 2 s, or a started query exceeds 12 s. | EE | `src/Storage/Monitor.cpp:251-272`, `src/Storage/SizeWait.h:9-14` |
| If the RPC timed out on the EE, the worker holds all card work until the broker gets the late reply, then waits for the token (`ServiceLateSize`). A launch pause or the 12 s limit ends the hold. | EE | `src/Storage/Monitor.cpp:274-296`, `:407-413` |

`FreeBytesOf` reports `free_kib * 1024` only for a readable card with a known value (`src/Storage/Monitor.cpp:466-480`). USB free space is not reported on `main`. A design that reads it through the mass storage driver's `devctl` and publishes it through this same size protocol is on the unmerged branch `ps2-264-usb-free-space` (C705).

## Settings, config and cache files

All files live in the folder of the launcher ELF (`argv[0]`).

| File | Format | Read | Written |
|---|---|---|---|
| `launcher.cfg` | Text, one `key=value` per line. Unknown lines are kept. Max 8192 bytes. | Worker, when the file's device is ready; direct devices are tried up to 3 times. For `host:` the display keys are also read once before the IOP reset (`ReadStoredDisplay`). | Worker, after the pins or settings changed, with retry backoff 1, 2, 4, 8 s, then every 8 s; and once without waiting before a launch (`FlushConfig`). Written as a whole-file write (`WriteTextFile`), not through the safe replace flow (`src/Storage/Config.cpp:204-257`). Nothing is written until a read has worked. |
| `launcher.cache` | Binary app library cache, see below. Max 2 MiB; 64 KiB on a memory card. | Worker, when the boot device is ready; falls back to `launcher.cache.tmp` if the final file is missing or invalid. | Worker, after all walks end and the app list changed, once per session (`WriteCacheWhenIdle`, `src/Storage/AppDiscovery.cpp:342-351`). Only on a memory card or USB drive; on `host:` or a disc the cache stays in memory. |
| `launcher.cache.tmp` | Same as `launcher.cache` | Recovery only | Step 1 of the cache write |
| `input.script` | Debug pad script (`src/Platform/InputScript.h:3-8`) | Only when the launcher starts from `host:`; `INPUT_SCRIPT_ENABLED` removes it | never |
| `<program>.arg` | One argument per line | At launch | never |

### `launcher.cfg` keys

From `src/Storage/SettingsText.h:8-12` and `src/Storage/ConfigText.h:8-14`. The first line of a key counts; a missing key or unknown value gives the default; a key is added at the end only when its value is not the default.

| Key | Values | Default | `Settings` field |
|---|---|---|---|
| `colours` | `steel`, `ice`, `gunmetal`, `cobalt` | `steel` | `Colours` |
| `motion` | `full`, `reduced` | `full` | `Motion` |
| `confirm` | `region`, `swapped` | `region` (Circle confirms on a Japanese console, Cross elsewhere) | `Confirm` |
| `video` | `480i`, `576i`, `480p`, `720p`, `1080i` | `480i` | `Video` |
| `iconanimation` | `on`, `off` | `on` | `IconAnimation` |
| `sort` | `name`, `changed`, `size`, `title` | `name` | `FilesSort` |
| `position` | `x,y`, each -32 to 32 | `0,0` | `Position` |
| `pin` | full path, one line per pin, in Home order | none; at most 16 pins (`src/Storage/Pins.h:13`) | pin list |

Settings flow (`src/Storage/Settings.h:66-93`, `src/Storage/SettingsMerge.h`): the frame thread owns `CurrentSettings`; `ChangeSettings` sends a versioned copy to the worker; the worker publishes the loaded file settings; `UpdateSettings` merges them field by field, keeping fields the user already changed. A new field needs a bit in `SettingField` and a line in each function of `SettingsMerge.cpp`. The video mode is stored only when the user keeps it in the Settings trial dialog; the picture position is stored when the focus leaves its row (`src/Ui/SettingsScreen.h:61-77`).

### `launcher.cache` format

From `src/Storage/AppCacheFormat.h:8-22`. Little-endian.

| Part | Size | Fields |
|---|---|---|
| Header | 32 bytes | magic `PS2LCACH`, version u16 (1), header size u16, volume count u32, file size u32, sequence u32, CRC-32 u32 (whole file, CRC field as 0), reserved u32 |
| Volume block | 40 bytes | kind u8, port u8, reserved u16, serial u32, sectors u32, fingerprint u32, generation u32, last seen u32, entry count u32, text bytes u32, block size u32, reserved u32 |
| Entry | 24 bytes | path offset u32, title offset u32, size u32, modified u32, path length u16, title length u16, flags u16, reserved u16 |
| Text | variable | Paths and titles without terminators |

At most 16 volumes; when the file is too large, volumes with the oldest `LastSeen` are removed (`PruneCache`). Volumes are keyed by `VolumeIdentity` (card port and root fingerprint; for FAT/exFAT the root fingerprint), so a drive moved to another port keeps its block. The write is staged one step per worker tick: write temp, verify, remove old final, write final, verify, remove temp (`src/Storage/ReplaceFlow.h`, `src/Storage/AppCacheStore.h:35-38`).

### App discovery

| Rule | Value | Where |
|---|---|---|
| Walk depth | 8 folders below the root | `src/Storage/VolumeWalk.h:12` |
| Programs per volume | 4096 | `src/Storage/AppList.h:12` |
| Root folders walked first | `APPS`, `BOOT` | `src/Storage/WalkRules.h:13` |
| Skipped folders | OS and trash folders at every depth | `src/Storage/WalkRules.h` |
| Time slice | 10 ms of walking per worker tick, yields for a launch pause or a launch check | `src/Storage/AppDiscovery.cpp:24`, `:306-329` |
| Cache use | Cached programs are shown at once; the walk corrects them; if more than half differ (with a minimum count) the cache block is stale and dropped | `src/Storage/AppMerge.h:7-33` |
| Title | `icon.sys` title of the folder, else the file name without `.elf` | `src/Storage/AppList.h:36` |

## Icons

Pipeline from file to screen:

| Stage | Thread | Type / function | Where |
|---|---|---|---|
| Screen asks for an icon (`SOON` reads only, `VISIBLE` also uploads the texture) | frame | `Ui::NeedIcon`, `WantAppIcon` | `src/Ui/IconStore.cpp:339`, `src/Ui/AppIcon.h:18-19` |
| Store starts reads for needed icons; queue of 4 | frame to worker | `Storage::RequestIconRead` | `src/Storage/IconRead.cpp:20`, `:184` |
| Read `icon.sys` (or `ICON.SYS`, at most 1024 bytes), take the list icon name | worker | `Storage::ParseIconSys`, `IconSys` | `src/Storage/IconSys.h` |
| Read the `.icn` file (first buffer 64 KiB, grows to the largest valid file) | worker | `ServiceIconRead` | `src/Storage/IconRead.cpp:24-33`, `:212` |
| Parse the `.icn`: up to 8 shapes, 6144 vertices, 32 animation frames, 256 keys, 128x128 16-bit texture (raw or compressed) | worker | `Storage::ParseIcn`, `IcnModel` | `src/Storage/IcnModel.h:10-17`, `src/Storage/IcnModel.cpp:243` |
| Pack into one aligned block: normalised positions (centre at origin, farthest vertex at 1, file y kept and z flipped to the view axes), normals, UVs, colours, tracks, keys, lights from `icon.sys`, texture in PSMCT16 | worker | `Storage::PackIconAsset`, `IconAssetHeader`, `IconBytes` | `src/Storage/IconAsset.h:27-67`, `src/Storage/IconAsset.cpp:315` |
| Store takes results, keeps decoded icons, uploads textures | frame | `Ui::UpdateIconStore`, `ViewIconAsset` | `src/Ui/IconStore.cpp:378`, `src/Storage/IconAsset.cpp:339` |
| Animate, turn about the vertical axis only, project in parallel, light (each channel at most 1), back-face cull (closed solids), sort far to near | frame | `Ui::WeightsAt`, `Ui::BuildIconMesh` | `src/Ui/IconMesh.cpp:275`, `:350` |
| Draw as triangles with the texture | frame | `Ui::DrawAppIcon`, `DrawList::DrawTriangles` | `src/Ui/AppIcon.cpp:71` |

Real save icons are drawn with plain rotation only, no custom view matrix (decision in C733). The icon replaces the placeholder cube; its unit sphere has a radius of 1.3 half cube edges (`src/Ui/IconMesh.h:14`). If an icon is not ready, invalid or over budget, the caller draws the cube.

Budgets:

| Budget | Value | Where |
|---|---|---|
| Decoded icons in EE memory | 40 slots, 4 MiB total, least recently used dropped first | `src/Ui/IconStore.cpp:20-21` |
| Icon textures in VRAM | 32 slots of 4 pages | `src/Ui/IconStore.cpp:25` |
| Texture uploads per frame | 2 | `src/Ui/IconStore.cpp:28` |
| Records (known folders) | 192 | `src/Ui/IconStore.cpp:27` |
| Retry of a folder without an icon | after 1200 frames | `src/Ui/IconStore.cpp:31` |
| Vertices per frame, all icons | 6144 | `src/Ui/AppIcon.cpp:15` |
| Extra vertices for the focused icon | 1024 (worst frame 7168) | `src/Ui/AppIcon.cpp:17-19` |
| Large icon (drawn only when focused) | more than 2048 vertices | `src/Ui/AppIcon.cpp:22` |
| Draw-list writes kept for the rest of the screen | 6000 (3 writes per vertex) | `src/Ui/AppIcon.cpp:25-26` |
| Max vertices in a valid `.icn` | 6144 | `src/Storage/IcnModel.h:13` |
| Animation clock | 60 frames per second, wraps at 1,048,576 frames, stops with Reduced motion or icon animation off | `src/Ui/AppIcon.cpp:29`, `:42` |

## Directory reference

### `src/Core`

| File | Owns |
|---|---|
| `Types.h` | Integer aliases. |
| `Log.h/.cpp` | `Core::Log(format, ...)`; messages start with a subsystem tag (`"Storage: ..."`). Output goes to stdout. |
| `FixedString.h` | `FixedString<N>`: inline storage, always zero-terminated, `IsCut` after truncation. |
| `EditBuffer.h` | Line of text with cursor and limit, for text entry. |
| `SlotPool.h` | Fixed slot set with owners and least-recently-used eviction (icon store). |
| `SpscRing.h` | Lock-free single-producer single-consumer ring. |
| `MoveItem.h` | Move one item in an array (pin reorder). |
| `Crc32.h` | constexpr CRC-32 (IEEE 802.3). |
| `Hash.h` | Case-insensitive FNV-1a. |
| `ByteSize.h/.cpp` | `"512 B"`, `"96 KB"`, `"1.4 MB"`. |

### `src/Platform`

| File | Owns |
|---|---|
| `Thread.h/.cpp` | `StartThread`, `StopThread`, `SetCurrentPriority`, `SleepMilliseconds`, priorities. |
| `Lock`, `Event` | Semaphore-backed lock and non-counting event. |
| `Vblank` | Vblank interrupt handler, `WaitVblank`, `TakeElapsedFields`. |
| `Pad`, `PadMapping` | libpad port 1; held/pressed/repeated; confirm button swap; left stick as D-pad; right stick fast scroll; repeat 18 then every 4 frames, scroll 8 then every 2 (`PadMapping.h:23-26`). |
| `InputScript`, `InputScriptPlayer` | Debug pad script parser and player. |
| `Iop`, `IopFile` | IOP reset, patches, module loads; IOP `stat` and folder reads with basic/extended dirent layouts. |
| `Broker` | SIF RPC broker thread with timeout and quarantine. |
| `Clock` | CD/DVD library start and console clock with time zone and DST. |
| `Power` | Console power off through the CD/DVD controller. |
| `Exec` | `StartElfProgram` via `LoadELFFromFile`. |
| `BootTimeline`, `BootTimer` | Boot milestones from the Count register (294.912 MHz). |
| `Deadline` | `ReadCycleCount`, `HasElapsed`, `Stopwatch` (64-bit extension of the 32-bit Count). |
| `DirtyGate` | Draws one more frame per buffer after the last change. |
| `Demangle.cpp` | Replaces `__cxa_demangle` so the demangler is not linked (C678). |

### `src/Gs`

| File | Owns |
|---|---|
| `VideoMode` | Mode table, scaling, snapping, half-pixel, scissor, picture limits. |
| `VideoSelect` | Boot arguments, held-button mode choice, console region enum. |
| `VideoRequest` | One-run mode request from Settings; `ActiveModeId`. |
| `VideoFollower` | Applies held buttons, requests and the stored setting each frame. |
| `Display` | GS reset, `SetGsCrt`, PMODE, DISPLAY/DISPFB, picture position, `ShowBuffer`, `ShowBlack`. |
| `Vif1Channel`, `GifChannel`, `VifCode` | DMA channel start, bounded waits, VIF codes and DMA tags. |
| `Stall` | Bounded waits and the magenta stall screen. |
| `DrawList` | Frame chain builder (see above). |
| `PolygonClip` | Convex polygon clip with interpolated alpha. |
| `Texture` | VRAM bump allocator, `LoadFont`, `LoadImage16`, `ReserveImage16`, `ReloadImage16`. |
| `Font` | Glyph atlas type for characters 32 to 126; others draw as `?`. |
| `Dither` | Blue-noise quantisation to PSMCT16 texels. |

### `src/Storage`

| Group | Files |
|---|---|
| Worker and devices | `Worker`, `Device` (device table), `Monitor` (EE side of the IOP monitor), `MonitorTable`, `SizeWait`, `BatchReader`, `Retry`, `DiscInfo` (reads `SYSTEM.CNF` once per disc, publishes the title ID) |
| Listings and Files | `Directory`, `EntryKind`, `EntryOrder`, `SortMode`, `FileDate`, `CardClock`, `FileName`, `FileSize`, `FolderAccess`, `Path` |
| File operations | `FileOps` (copy, move, delete, rename by copy, new folder, paste), `OperationPlan`, `TreeCopy`, `TreeDelete`, `TreeSupport`, `CopyResume`, `ReplaceItem`, `ReplaceFlow`, `TransferRules`, `Clipboard`, `ItemList`, `TextFile` |
| Apps | `AppDiscovery`, `AppCatalogue`, `AppList`, `AppMerge`, `AppCacheFormat`, `AppCacheStore`, `VolumeWalk`, `WalkRules`, `FolderStack`, `VolumeIdentity`, `VolumeIdentityRead` |
| Config and settings | `Config`, `ConfigText`, `Settings`, `SettingsText`, `SettingsMerge`, `StoredVideo`, `PicturePosition`, `Pins` |
| Icons | `IconSys`, `ShiftJis` (title decoding), `IcnModel`, `IconAsset`, `IconRead` |
| Console | `RomVersion`, `RomRegion`, `ConsoleInfo`, `ConsoleInfoText` |
| Launch support | `LaunchCheck` (worker-side ELF check), `InputScriptLoad`, `HexRead`, `HexWindow` |

No device on this program can rename a file; rename and replace are implemented as copy plus remove (`src/Storage/FileOps.h`, `src/Storage/ReplaceFlow.h`).

### `src/Motion`

| File | Owns |
|---|---|
| `Clock` | Field count since start; field rate follows the video mode (59.94 or 50). |
| `Timeline`, `Tween`, `Curve`, `Loop` | Time spans, CSS-style transitions, cubic-bezier, cyclic phases. |
| `Tokens` | All durations and curves of the launcher; a move with `ReducedSeconds` 0 jumps under Reduced motion. |
| `Mode` | The only holder of the Motion setting and the icon-turn switch. |
| `Activity` | Notes that keep the frame gate drawing while a motion runs. |

### `src/Ui`

| Group | Files |
|---|---|
| Shell and frame | `Shell`, `FrameDirty`, `Veil`, `ContentDim`, `Appearance`, `ButtonMap`, `Layout` (5% safe area) |
| Screens | `HomeScreen`, `HomeScene`, `AppsScreen`, `AppsFilter`, `AppsMenu`, `FilesScreen`, `FilesActions`, `HexView`, `HexViewText`, `SettingsScreen`, `SettingsRows`, `DeviceRail`, `TopBar` |
| Overlays | `OptionsMenu`, `PinMenu`, `HelpOverlay`, `HelpRows`, `ConfirmDialog`, `ConfirmQuestion`, `ConfirmBody`, `TextEntry`, `KeyGrid`, `LaunchNotice`, `LaunchText`, `OperationReadout`, `ButtonStrip`, `StripFit` |
| Home pins | `HomeEntries` (the disc entry first while a disc is readable, then the pins), `PinCarousel`, `PinMotion`, `PinReorder`, `PinCaption` |
| Cubes and icons | `CubeView`, `CubeDraw` (also the glass disc with groove diffraction colour), `CubePanels`, `GlassLook`, `AppColour`, `AppIcon`, `IconStore`, `IconMesh` |
| Chrome and primitives | `Backdrop`, `ChromeBake`, `Palette`, `Widgets` (shared primitives; screens do not call `DrawList` for a shape a widget can draw), `RoundedRect` (2 px corners), `Swatch`, `StepperArrow`, `ProgressBar`, `PulseSquare`, `EmptyState`, `ClockLabel`, `FocusGlide`, `PanelRise`, `PendingValue`, `MarkSet`, `SortCarry`, `Fonts` |

Sections: Home, Apps, Files, Settings (`src/Ui/Shell.h:26-33`). Apps and Files have a device rail on the left; Left and Right move between rail and main pane.

### `src/Launch`

| File | Owns |
|---|---|
| `Launch` | Launch sequence and service restore. |
| `ElfCheck` | Header-only ELF check with a result per failure (`FILE_MISSING`, `NOT_ELF`, `NOT_MIPS`, ...). |
| `LaunchArgs`, `LaunchArgsFile` | Parse and read the `.arg` sidecar. |
| `SystemCnf` | Parse `SYSTEM.CNF` (`BOOT2` before `BOOT`, keys not case-sensitive) and make the title ID from the boot path. |

### `iop/monitor`

| File | Owns |
|---|---|
| `Protocol.h` | Shared EE/IOP layout (above). |
| `Monitor.c` | Module entry, threads, table DMA, probes, listing server, size requests. |
| `DeviceState.h/.c` | State machine, card status classification, size request window. Host-tested. |
| `BatchPack.h/.c` | Packing entries into a batch. Host-tested. |
| `CardExports.h/.c` | `mcman` export table check and free-space query. Host-tested. |
| `CardSpace.h/.c` | Resolves the `mcman` exports through `QueryLibraryEntryTable` and reads free space. |
| `imports.lst`, `irx_imports.h` | IRX import tables. |

## Host tests

`hosttest/*.cpp` compile the pure modules for the PC. The build scripts are in `tools/hosttest/`; commands and expected results are in [build-and-test.md](build-and-test.md).

| Test file | Covers |
|---|---|
| `Tests.cpp` | Core and Storage rules: CRC, edit buffer, clipboard, console info text, copy resume, entry order, hex window, item list, and more |
| `AppCacheTest.cpp` | Cache format, app list, merge, folder stack, volume identity |
| `BootTest.cpp` | Boot timeline, deadline, dirty gate |
| `IconTests.cpp` | `.icn` and `icon.sys` parsing, Shift-JIS, walk rules, launch args |
| `IconRenderTests.cpp` | Slot pool, icon asset packing, icon mesh |
| `InputTest.cpp`, `InputScriptTest.cpp` | Pad mapping, ROM region, button map, pin reorder, input script |
| `MonitorTests.cpp` | Batch reader, device states, entry kinds, file dates, table read, size wait, and the IOP C files `BatchPack`, `CardExports`, `DeviceState` |
| `MotionTest.cpp` | Motion package |
| `PicturePositionTest.cpp`, `PinMotionTest.cpp`, `SettingsTextTest.cpp`, `VideoModeTest.cpp` | Named modules |

## Unknowns

| Item | Status |
|---|---|
| Behaviour of 576i, 720p and 1080i on a real console over composite | The rig console uses composite, so only 480i/576i show there; all five modes were switched on an HDMI session (C711). Per-mode picture correctness beyond that is not recorded here. |
| Frame time per field for worst-case screens | Not measured in the code; budgets in `AppIcon.cpp` are design limits. |
| Whether `launcher.cfg` survives a power loss during a write | The write is a whole-file write without the temp/verify flow; no test recorded. |
