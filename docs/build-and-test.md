# Build and test

How to build techlauncher and run its host tests. Facts are as of `main` at 950808d (2026-12-13).

## Toolchain

| Item | Value | Source |
|---|---|---|
| Build tool | `ps2build` v1.0.0 (`ps2build version`) | installed copy |
| Compiler | LLVM toolchain (`toolchain: llvm` in `ps2.yaml`) | `ps2.yaml` |
| Install location | `%LOCALAPPDATA%\ps2build` (`ps2build.exe`, `llvm-toolchain\`, `packages-llvm\`, `tools\`) | installed copy |
| Packer | `%LOCALAPPDATA%\ps2build\tools\ps2pack.exe` | `build/build.ninja`, rule `ee_pack` |
| Component versions | `%LOCALAPPDATA%\ps2build\versions.yaml` (llvm-toolchain v1.0.0, sdk-core v0.1.0, sdk-world v0.1.0, tools v2026.11.04) | installed copy |
| Update | `ps2build update` | |

`ps2build` resolves its tools from its own install folder, not from an environment variable.

### Compiler flags

EE target `launcher`, from `ps2.yaml`:

```
-std=c++20 -fno-exceptions -fno-rtti -Wall -Wextra -fdata-sections -fno-threadsafe-statics
```

`ps2build` adds `-O2 -ffunction-sections -G0 -D_EE -D__ps2sdk__` for the EE and links with `--gc-sections` (`build/compile_commands.json`; PS2-264 comment 677). There is no debug build: no `-g`, and the ELF is stripped before packing (comment 677).

IOP target `monitor` (C, `iop/monitor/*.c`): `ps2build` compiles it with `-Os -std=gnu23 -msoft-float -ffreestanding`.

Build rules:

| Rule | Detail |
|---|---|
| Warnings | Build must finish with zero warnings. |
| LTO | Not used. `-flto` fails at link because the embedded IRX objects and libc++/libunwind objects are not LTO objects (comment 678). Needs toolchain support. |
| `-Os` | Measured, not applied: about 7% smaller packed file; kept at `-O2` for frame smoothness (comment 677). |
| Demangler | `src/Platform/Demangle.cpp` defines `__cxa_demangle` so the libc++abi demangler is not linked (comment 678). |

## Building

Run from the repository root:

```
ps2build build
```

| Flag | Meaning |
|---|---|
| `-c <file>` | build definition (default `ps2.yaml`) |
| `-o <dir>` | output folder (default `build`) |
| `--toolchain gcc\|llvm` | override `toolchain:`; this project uses `llvm` |

`build/` is in `.gitignore`. `build/compile_commands.json` is written for editors.

### Outputs

Sizes from the build of `main` at 950808d (`launcher/build/bin`, 2026-12-13 09:56; matches PS2-264 comment 732).

| File | Bytes | What it is |
|---|---|---|
| `build/bin/launcher.elf` | 1,003,472 | stripped EE program, all IRX modules embedded |
| `build/bin/launcher-packed.elf` | 355,744 | `launcher.elf` LZMA-packed by `ps2pack` (`pack: true`) |
| `build/bin/monitor.irx` | 18,828 | IOP module from `iop/monitor/`, also embedded in the ELF |
| `build/obj/launcher/launcher.unstripped.elf` | 1,716,656 | before strip, keeps symbols |

Embedded IRX modules (`embed_irx` in `ps2.yaml`): `usbd`, `bdm`, `bdmfs_fatfs`, `usbmass_bd`, `monitor`. EE libraries: `cdvd`, `pad`, `patches`, `elf-loader2`.

### Packed ELF hangs on a real console

| Item | Status |
|---|---|
| Symptom | Packed ELF loads through ps2link, then a black screen with video signal; console still answers ping. The launcher never reaches its IOP reset, so the hang is in the unpacker stub or right after it (comment 731). |
| Emulator | The same packed file boots in PCSX2 when booted directly (comment 731). |
| Unpacked ELF | `launcher.elf` has worked on the console throughout (last confirmed at 0b3cdcf, comment 731). Give testers the unpacked ELF. |
| Ruled out | Cache flush: the stub already calls `FlushCache(0)` and `FlushCache(2)` before `ExecPS2`. Memory overlap: packed segment 0x1cac080..0x1d07a48, target 0x100000..0x9417d4 (ps2pack findings notes). |
| Leading suspect, unproven | ps2link runs the user ELF as a thread (`SifLoadElf` plus `CreateThread`), not with `ExecPS2`. The stub calls `SetupThread` (switching to a stack at 0x1FE0000..0x2000000) and then `ExecPS2` from that non-main thread. A LOADHIGH ps2link build (0x1ee8000..0x2000000) would overlap that stack. PCSX2 tests booted the ELF directly, so this path was never exercised there. |
| Next steps | Reproduce in PCSX2 by booting ps2link and sending the packed ELF, not a direct boot. Candidate fix in ps2pack's stub: drop `SetupThread`, use a stack in the stub's own bss, and either jump to the entry after the cache flush under ps2link or keep `ExecPS2` for the EELOAD path. ps2pack lives in the tools repository, not in this one. |
| Unknown | Which ps2link build the console uses. Whether unpacked 09817ce boots on the console (needs a power cycle, comment 731). |

## Host tests

The host tests are plain C++ programs in `hosttest/` that compile the platform-independent parts of `src/` (and the C files in `iop/monitor/`) with the host compiler. They check logic only; nothing in `src/Gs/` (except for `VideoModeTest`) or SDK-dependent `src/Platform/` code is built.

### Requirements

| Tool | Version used | Note |
|---|---|---|
| Python | 3.11.9 | runs the build scripts |
| `clang` / `clang++` on PATH | 22.1.8, target `x86_64-pc-windows-msvc` | host compiler; links with `lld-link` against the MSVC runtime |

### Scripts

All in `tools/hosttest/`. Each computes the repository root as two folders above itself, so run them from any folder. Executables and objects go to `build/hosttest/`.

| Script | Builds and runs |
|---|---|
| `build.py [Test.cpp ...]` | each named test in `hosttest/`, or all of them with no argument. Follows `#include "..."` from the test into `src/` and `iop/monitor/`, adds the matching `.cpp` files, skips `src/Gs/` and the SDK-bound `src/Platform/` files, and adds `BatchPack.c`, `DeviceState.c`, `CardExports.c` for `MonitorTests`. |
| `tests_main.py` | `hosttest/Tests.cpp` only. Adds the `.cpp` for each header the test includes directly, plus the files named in the `EXTRA` environment variable. |
| `vm.py` | `hosttest/VideoModeTest.cpp` only, including the `src/Gs/` sources it needs. Also reads `EXTRA`. |
| `stub_deadline.cpp` | linked into every test: `Platform::ReadCycleCount` returning 0, no-op `Platform::Lock`, no-op `Platform::SetConfirmButton`. |

Commands, from the repository root (Git Bash):

```
python tools/hosttest/build.py
EXTRA="Storage/Device.cpp Storage/FileName.cpp" python tools/hosttest/tests_main.py
python tools/hosttest/vm.py
```

PowerShell form for `EXTRA`:

```
$env:EXTRA = "Storage/Device.cpp Storage/FileName.cpp"; python tools/hosttest/tests_main.py
```

A pass is exit code 0 from the test program (`run rc 0` in `build.py` output, `0` on the line after `rc 0` in the other two) and zero failures in the last line.

### Expected results on main (950808d)

Run from this worktree on 2026-12-13; all pass.

| Program | Script | Last line printed |
|---|---|---|
| AppCacheTest | `build.py` | 10333 checks, 0 failures |
| BootTest | `build.py` | 29 checks, 0 failures |
| IconRenderTests | `build.py` | 172 checks, 0 failures |
| IconTests | `build.py` | 33678 checks, 0 failures |
| InputScriptTest | `build.py` | All input script checks passed |
| InputTest | `build.py` | All input checks passed |
| MonitorTests | `build.py` | 446 checks, 0 failures |
| MotionTest | `build.py` | 286 checks, 0 failures |
| PicturePositionTest | `build.py` | All tests passed |
| PinMotionTest | `build.py` | 17 checks, 0 failures |
| SettingsTextTest | `build.py` | All tests passed |
| Tests | `tests_main.py` with `EXTRA` | 2991 checks, 0 failures |
| VideoModeTest | `vm.py` | video mode tests: 0 failures |

Counted checks total 47,952 over the eight programs that print a count. Counts change as tests are added; branches report their own counts in PS2-264 comments (for example comment 723: Tests 2982, Monitor 461 on `ps2-264-usb-free-space`).

### What each test covers

| Program | Main headers under test |
|---|---|
| AppCacheTest | `Storage/AppCacheFormat`, `AppList`, `AppMerge`, `FolderStack`, `VolumeIdentity`, `Core/Crc32` |
| BootTest | `Platform/BootTimeline`, `DirtyGate` |
| IconRenderTests | `Storage/IcnModel`, `IconAsset`, `IconSys`, `Ui/IconMesh`, `Core/SlotPool` |
| IconTests | `Storage/IcnModel`, `IconSys`, `ShiftJis`, `WalkRules`, `Launch/LaunchArgs` |
| InputScriptTest | `Platform/InputScript`, `PadMapping` |
| InputTest | `Platform/PadMapping`, `Ui/ButtonMap`, `PinReorder`, `Core/MoveItem`, `Storage/RomRegion` |
| MonitorTests | `Storage/BatchReader`, `MonitorTable`, `SizeWait`, `FileDate`, `Core/SpscRing`, IOP `BatchPack.c`, `DeviceState.c`, `CardExports.c` |
| MotionTest | `Motion/*` (Activity, Clock, Loop, Mode, Curve, Timeline, Tween) |
| PicturePositionTest | `Storage/PicturePosition` |
| PinMotionTest | `Ui/PinMotion`, `Core/MoveItem` |
| SettingsTextTest | `Storage/ConfigText`, `SettingsText` |
| Tests | Storage file-operation logic (Clipboard, CopyResume, OperationPlan, ReplaceFlow, TransferRules, Path, SortMode, ...) and Ui text and state helpers |
| VideoModeTest | `Gs/VideoMode`, `Gs/VideoSelect` |

### Harness quirks

| Quirk | Detail |
|---|---|
| `build.py` fails on `Tests.cpp` | Its include closure pulls in `Storage/FileTree.cpp`, `TreeCopy.cpp` and others that need `unistd.h`, `sys/statvfs.h` or `sifrpc.h`. Expected; use `tests_main.py`. |
| `build.py` fails on `VideoModeTest.cpp` | It skips `src/Gs/`, so `Gs::FindModeByName`, `ScaleFine` and others are undefined at link. Expected; use `vm.py`. |
| `tests_main.py` needs `EXTRA` | Without it the link fails on `Storage::Describe` (`Storage/Device.cpp`) and `Storage::CompareNames` (`Storage/FileName.cpp`), which `Tests.cpp` needs through other headers. `EXTRA` is a space-separated list of paths relative to `src/`. When a change adds such an indirect dependency, add its file to `EXTRA`. |
| Warning from the stub | `Platform/Lock.h`: private field `_semaphore` is not used (`-Wunused-private-field`). Harmless on the host; the PS2 build has no warnings. |
| Exclusion list in `build.py` | Files named `Deadline`, `Pad`, `Lock`, `Thread`, `Event`, `Iop`, `Exec`, `Power`, `Broker`, `Vblank`, `Clock`, `Demangle`, `BootTimer`, `IopFile` under `src/Platform/` are never compiled. A new SDK-bound Platform file that a test reaches must be added there, or stubbed in `stub_deadline.cpp`. |
| Sanitizer and fuzz runs | Verifiers have built ad hoc ASan/UBSan fuzz harnesses for single branches (comment 732: 735,624 checks on `ps2-264-large-icons`). Those harnesses are not in the repository. |

## Generated assets

Run from the repository root. Both scripts write C++ sources under `src/Assets/` that start with "Generated by ... Do not edit this file." Commit the generated files.

| Script | Output | Requirements |
|---|---|---|
| `python -P tools/make_font_atlas.py` | `src/Assets/Font*.cpp` (14 atlases) | Pillow (13.0.0 used); fonts in `assets/fonts/ibm-plex-sans/` (Regular, SemiBold, OFL licence) |
| `python -P tools/make_blue_noise.py` | `src/Assets/BlueNoise.cpp` (64x64 void-and-cluster matrix, ranks 0..4095, seed 20261212) | none |

Font atlas facts:

| Item | Value |
|---|---|
| Format | 4 bits per pixel, uploaded as GS PSMT4 with a 16-level alpha colour table (comment 590) |
| Atlas width | 256 px; characters 32 to 126 (95 glyphs), 2 px padding |
| Text fonts | 12 entries in `FONTS` in the script: IBM Plex Sans Regular and SemiBold at 12 to 28 px |
| Symbol sets | `SYMBOL_FONT` (18 px: cross, triangle, square, circle) and `ICON_FONT` (12 px file list icons: folder, program, document), drawn from line paths on a 12-unit grid with 8x oversampling |
| Size | 169,984 bytes raw for 14 atlases, about 30 KB after LZMA in the packed ELF (comment 679) |
| 2-bit atlases | Measured and rejected: saves about 12 KB packed, but loses edge quality (comment 679) |

To change a font size or add a font, edit the `FONTS` or `SYMBOL_SETS` table in the script, run it, and update `src/Assets/Fonts.h` if a symbol was added.
