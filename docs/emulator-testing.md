# Emulator testing (PCSX2 instance farm)

How the launcher is run and checked in PCSX2 on the development PC. Console runs are in
[console-testing.md](console-testing.md).

PCSX2 is used for screen checks and regressions only. It does not model EE caches or real I/O timing, so timing
numbers and hardware-only behaviour must come from the console (plan, "PCSX2: for regressions only"; ticket PS2-264
comment 731: the packed ELF boots in PCSX2 but hangs on the console).

## Farm layout

Root: `D:\_PLATFORMS\PLAYSTATION\PS2DEV\scratch\pcsx2-farm` (comment 664).

| Path | Content |
|---|---|
| `inst1` .. `inst5` | One complete portable PCSX2 copy each: `pcsx2-qt.exe` and its DLLs, an empty `portable.ini`, `inis\PCSX2.ini`, `bios\`, `memcards\card1.ps2`, `memcards\card2.ps2`, `logs\emulog.txt` |
| `run_instance.ps1` | Starts one instance with an ELF, saves window captures, stops that process (copy: `tools/emulator/run_instance.ps1`) |
| `test\` | Two old capture PNGs, not used |

Each instance has its own settings, its own log and its own pair of memory cards, so several instances can run at
the same time without touching each other or the installed PCSX2 in Documents.

Instance use so far (not a rule, check the ini before use):

| Instance | Used for | State seen on 2026-12-13 |
|---|---|---|
| inst1 | Vignette checks | `Renderer = -1` (automatic, hardware) |
| inst2 | Software-renderer checks, native frame dumps (text fix) | `Renderer = 13` (software); extra folder card `memcards\icondiag_fc.ps2\` |
| inst3 | USB image tests, card write tests | `Renderer = -1` |
| inst4 | Screen checks of most branches | `Renderer = -1` |
| inst5 | Private instance for the packed-ELF boot check (comment 731) | `Renderer = -1` |

All five have `[USB1] Type = Msd` with `Msd_ImagePathMsd` pointing at a `test.vhd` in the owner's user Downloads folder; set your own image
before a USB test (see below). `EnablePINE = false` in all five. The PCSX2 version of the copies is unknown.

### Settings that matter

| Section / key | Value | Why |
|---|---|---|
| `[Folders] Bios` | `bios` | BIOS inside the instance folder |
| `[Folders] MemoryCards` | `memcards` | Cards inside the instance folder |
| `[EmuCore] HostFs` | `true` | Gives the ELF a `host:` device rooted at the ELF's folder |
| `[EmuCore] EnableFastBoot` | `false` | As set; the ELF is started with `-elf` |
| `[MemoryCards] Slot1_Filename` / `Slot2_Filename` | `card1.ps2` / `card2.ps2` | Instance cards |
| `[EmuCore/GS] Renderer` | `-1` hardware (automatic), `13` software | Software for pixel judgement |
| `[USB1] Type`, `Msd_ImagePathMsd` | `Msd`, image path | USB mass-storage image |
| `[Logging] EnableEEConsole`, `EnableIOPConsole` | `true` | Launcher `printf` lines go to `logs\emulog.txt` |

## Creating a new instance

1. Make a folder `pcsx2-farm\inst<N>`.
2. Copy a portable PCSX2 build into it (`pcsx2-qt.exe` with all DLLs and `resources\`). Create an empty
   `portable.ini` so PCSX2 keeps its settings in the folder.
3. Copy `inis\PCSX2.ini` from an existing instance. Give it its own `PINESlot` if PINE is ever turned on.
4. Copy the BIOS files from the owner's own PCSX2 installation on the same PC into `bios\` (comment 664). Never put
   BIOS files in the repo or send them anywhere.
5. Put two formatted cards in `memcards\` as `card1.ps2` and `card2.ps2` (the first ones were copied from the generic
   `Mcd001.ps2`/`Mcd002.ps2`, comment 664).
6. Check: boot the launcher with `run_instance.ps1 -Instance <N>`; the log shows `Launcher: Started` and both cards
   become ready.

`run_instance.ps1` builds the instance path from its own folder (`$PSScriptRoot\inst<N>`), so keep it in the farm
root. `run_instance_gameargs.ps1` has the farm root written in it
(`D:\_PLATFORMS\PLAYSTATION\PS2DEV\scratch\pcsx2-farm`); change that line if the farm moves.

## Rules

| Rule | Detail |
|---|---|
| One run per instance | The script exits with code 2 and "Instance N is in use" if that instance's `pcsx2-qt.exe` is running. Wait and retry; never start a second process on the same folder |
| Back up and restore | Before a run that changes settings or cards, copy `inis\PCSX2.ini`, `memcards\card1.ps2` and `memcards\card2.ps2` aside; restore them afterwards and compare (`cmp`) to prove the restore |
| Stop only your own process | Stop the emulator by the process id you started (`Stop-Process -Id`). Never stop all `pcsx2-qt.exe` processes: other agents and the owner run their own |
| Never capture the desktop | Capture only the emulator window (`PrintWindow` on its handle, as the script does) or use native frame dumps. A desktop capture shows the owner's screen |
| Never touch the owner's PCSX2 | The installed PCSX2 in Documents and its cards are the owner's; earlier runs wrote test folders to one of their cards (comment 664) |
| No BIOS, binaries or card images in git | They stay in the farm |

## Running a check

```
powershell -NoProfile -File tools\emulator\run_instance_gameargs.ps1 `
  -Instance 4 -Elf D:\path\run\launcher.elf -Prefix D:\path\caps\home_ -Count 4 -GapMs 400 -Settle 12 -GameArgs "480i"
```

| Parameter | Meaning |
|---|---|
| `-Instance` | Farm instance number |
| `-Elf` | ELF to boot; its folder becomes `host:` |
| `-Prefix` | Capture path without the number; files are `<Prefix>0.png`, `<Prefix>1.png`, ... |
| `-Count`, `-GapMs` | Number of window captures and the gap between them (default 4 and 400 ms) |
| `-Settle` | Seconds between start and the first capture (default 6; checks with an input script used 12 to 120) |
| `-GameArgs` | Only in `run_instance_gameargs.ps1`: passed with PCSX2 `-gameargs` and arrives as `argv[1..]`, for example a video mode name `480i`, `576i`, `480p`, `720p` or `1080i` |

PCSX2 is started with `-batch -nogui -elf <path>`. The program sees `argv[0]` as `host:<name>.elf`, and the log
shows `HLE Host: Set 'host:' root path to: <folder of the ELF>`. After the captures the script stops the process.
The log of the run is `inst<N>\logs\emulog.txt`; copy it out before the next run overwrites it.

A run folder normally holds:

| File | Needed for |
|---|---|
| `launcher.elf` | The program (unpacked `build/bin/launcher.elf` or `launcher-packed.elf`) |
| `launcher.cfg` | Settings and pins. Must exist, see below |
| `input.script` | Scripted pad input |
| Other files | Seen as the Host device in the launcher (copy tests) |

### launcher.cfg must exist beside the ELF

The launcher reads and writes `launcher.cfg` in the folder of `argv[0]` (`src/Storage/Config.h`). On PCSX2's
`host:`, a missing file does not read as "missing": the read fails with errno 5, the launcher logs
`Config: Failed to read host:launcher.cfg (errno 5), pins stay in memory and the file is not written`
(`src/Storage/Config.cpp:90`) and nothing is ever saved in that run (comments 707, 724; still open on main 950808d).
Put a `launcher.cfg` beside the ELF, empty or seeded with lines such as `video=480i` or `pin=<path>`. The read
then logs `Config: Read <n> pins from host:launcher.cfg`.

## input.script (scripted pad input)

Debug feature, compiled in while `INPUT_SCRIPT_ENABLED` is `true` in `src/Platform/InputScript.h`. The launcher
reads `input.script` from the folder of `argv[0]` only if `argv[0]` starts with `host:`
(`src/Storage/InputScriptLoad.cpp`). On a memory card or USB start the file is ignored.

Format: one command per line, `#` starts a comment line.

| Command | Effect |
|---|---|
| `wait <frames>` | Do nothing for that many frames |
| `press <buttons> [frames]` | Press and release; held for 2 frames if no count is given |
| `hold <buttons> <frames>` | Hold for that many frames |
| `stick <left\|right> <x> <y> <frames>` | Stick position, x and y from -100 to 100, y 100 is up |
| `mark <text>` | Logs `Script: <text> at frame N` (text up to 47 characters) |
| `end` | Ends the script; the real pad works again (`Script: end at frame N`) |

Buttons: `up down left right cross circle square triangle l1 r1 l2 r2 l3 r3 start select`, combined with `+`
(`l1+cross`).

| Limit | Value |
|---|---|
| File size | 4096 bytes; a larger file is not used |
| Commands | 128; later lines are skipped |
| Frames per command | 1 to 36000 |
| Errors listed | First 16 skipped line numbers, then a count |

Log lines: `Script: start with <n> commands`, `Script: Line <n> is not valid and is skipped`,
`Script: Failed to read <file> (errno <e>)`, the `mark` lines, `Script: end at frame N`.

`tools/emulator/make_script.py <out> "<tokens>"` writes a script from short tokens: `dN` down, `uN` up, `l`, `r`,
`x` cross, `o` circle, `t` triangle, `s` square, `a` l1, `b` r1, `S` start, `wN` wait, `mTEXT` mark. Each press is
followed by `wait 24`. Example: `make_script.py input.script "w120 b w30 d2 x mopened"`.

Typical script start: `wait 120` to let the boot finish, then the presses, with a `mark` before each capture point.
Match the capture times (`-Settle`, `-GapMs`) to the waits; the frame numbers in the `mark` lines show where the
script was.

## Software renderer and native frame dumps

PCSX2's hardware renderer hid a texel-sampling defect that the console showed (text shifted up and ragged; comment
710). Judge pixels, seams, dithering and text with the software renderer (`Renderer = 13`) and its native frame dumps,
not with window captures, which are scaled by the host.

Settings used for the text checks (`scratch\wt\textverify\pass.sh`), all in `[EmuCore/GS]`:

| Key | Value |
|---|---|
| `Renderer` | `13` |
| `DumpGSData` | `true` |
| `SaveFrame` | `true` |
| `SaveFrameStart` | `480` (first frame to save) |
| `SaveFrameCount` | `-1` (no limit) |
| `SaveFrameBy` | `60` (every 60th frame) |
| `SaveDrawStart`, `SaveDrawCount` | `0`, `100000000` |
| `linear_present_mode` | `0` |
| `SWDumpDirectory`, `HWDumpDirectory` | An empty folder per run |

`tools/emulator/setini.py <PCSX2.ini> Key=Value ...` sets keys in `[EmuCore/GS]` only, in place (the key must already
exist in the file). Back up the ini first and restore it after the run.

A dump is a PNG at the GS output size per saved frame, named like `10993_f00480_fr1_00000_C_16S.png` (`f00480` is the
frame number). The checks took the last file of the folder as the frame to judge. The dump folder fills quickly;
stop the run as soon as the needed frames exist.

## Memory card images

Instance cards are `inst<N>\memcards\card1.ps2` and `card2.ps2` (8 MB PS2 card images with ECC spare bytes).

`tools/cards/mc.py <card.ps2> [...]` prints, for each image, the free space (free clusters, in KiB and MB) and every
file with its size, as `folder/name(size)`. Use it before and after a run to prove a copy, delete or rename on a card,
and to see what the launcher wrote. Seed cards for a test are kept outside the farm and copied in before the run
(for example `scratch\wt\soak\cards0\`), then the card is copied out after the run as evidence.

## USB mass-storage image

1. Build a test image: `python tools/usb/mkfat.py usb.img manifest.json`. It writes a 128 MiB image with an MBR,
   one FAT32 partition (type 0x0C) at sector 2048, and a fixed tree: long names, a Unicode name, a 5-level folder,
   30 root files, a 1.5 MB file, `Work\` files for copy, delete and rename, and `APPS\Test\test.elf`. The manifest
   lists the SHA-256 of every file. The source ELF for `test.elf` is the path in `SRC_ELF` at the top of the script
   (`launcher\build\bin\launcher.elf`); build first or change it.
2. Keep an untouched copy (`usb.orig.img`) and copy it over `usb.img` before each test that needs a clean image.
3. Point the instance at it: in `inst<N>\inis\PCSX2.ini`, section `[USB1]`, set `Type = Msd` and
   `Msd_ImagePathMsd = <full path of usb.img>`. The image must not be open in another program during the run.
4. After the run: `python tools/usb/verify.py usb.img manifest.json` walks the FAT, reports structural problems
   (FAT copies differ, loops, cross-links, chain and size mismatch, LFN order and checksum, used clusters not
   reachable) and prints a `DIFF` line for every path whose content or presence differs from the manifest. Expected
   differences are the ones the test made (copied, deleted, renamed files).

This setup passed: mount, list root and a 5-deep folder, long names, USB to card, Host to USB, delete, rename, make
folder, folder tree copies, USB app discovery and launch, absent-at-boot (comments 698, 700). Not covered: hot plug,
the real USB driver layout on a console.

## Evidence a check produces

| Evidence | Where | Shows |
|---|---|---|
| Window captures | `<Prefix><i>.png` | Screen state by eye, at host scale (do not judge single pixels) |
| Native dumps | Dump folder, then copied as `<tag>.png` | Exact GS output, software renderer |
| Emulator log | `inst<N>\logs\emulog.txt`, copied per run | `Launcher: Started`, `Boot: ...`, `Config: ...`, `Script: ...` marks, storage and error lines |
| Card images after the run | Copied `card1.ps2`, listed with `mc.py` | What was written to the cards |
| USB image after the run | `verify.py` output | File system intact, content matches |
| Before/after pairs | Base build and fixed build with the same script, mode and frames | A fix changes what it should and nothing else |

A report of a check states which instance, renderer, ELF (commit), script and mode were used, what was seen, and
what was not covered (for example "PCSX2 only, not seen on the console").
