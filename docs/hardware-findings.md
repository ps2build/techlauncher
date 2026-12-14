# Hardware findings

Facts about the PS2, its BIOS modules, the SDK drivers and PCSX2 that the launcher work found by test or measurement.
This file is the canonical list of such facts. Design decisions are in the plan; open work is in [status.md](status.md).

Source keys:

| Key | Meaning |
|---|---|
| `cNNN` | Comment NNN on Windshift ticket PS2-264 (workspace PS2BUILD). |
| Console | Real PS2 on the test rig (console at 10.0.10.111), run through ps2link. The console model is not recorded. |
| PCSX2 | Emulator run (instances under `scratch/pcsx2-farm`). PCSX2 results are not proof of console behaviour. |
| Host | Host-side measurement or offline decode on the PC. |
| Older test | Console test from an earlier project in the same workspace, before PS2-264. |

## Video output

| Fact | Measured on | Source |
|---|---|---|
| RCA composite carries only 480i and 576i. 480p, 720p and 1080i give a black screen over composite. All earlier "black screen" console runs had this cause; no display-setup bug was found. | Console | c708 |
| The earlier guess "VGA cable does not accept 1080i" was wrong. The rig console uses composite. | Console | c682, c708 |
| Over an HDMI adapter, 480i, 576i, 480p, 720p and 1080i all show a picture when switched from Settings. | Console | c709, c711 |
| 1080i display values from the SDK libgraph table likely show half height. The launcher uses the gsKit values: DX/DY 236/38, DH 1080, SMODE2 written after SetGsCrt. 720p DX/DY 306/24. | Code reading against gsKit and libgraph | c687, c690 |
| 480p, 480i and 576i DISPLAY values in the launcher match gsKit and libgraph. | Code reading | c687, c690 |
| For interlaced modes, DY must be even. | Code reading | c691 |
| 1080i fits only in field mode (FFMD=1) at 540 lines per field: one 540-line buffer is shown in both fields. The code calls this SMODE2 bit the frame mode bit (`WritesFrameMode`, `AlternatesFields` false for 1080i, `src/Gs/VideoMode.h:41-47`, `:91`); it describes the same setup. | Plan, GS memory arithmetic, code | plan, Video section |
| On PAL consoles 480i is a 60 Hz signal. Whether a PAL display accepts it is not tested. | Not tested | c709 |

## GS rendering

| Fact | Measured on | Source |
|---|---|---|
| The GS samples a texture at the pixel's top-left corner, not its centre. With texel-edge UVs and bilinear filtering in scaled modes, the bottom texel row of each glyph got 30 to 38 percent weight in 480i/480p. Result: missing underscores, clipped glyph feet, "/" read as ";". Fix: nudge sprite UVs by half a pixel (commit 1396718, merge 09817ce). 1080i output is bit-identical after the fix. | PCSX2 software renderer, console photos | c710, c726, c730 |
| Text sat higher than in PCSX2 on the console. Offset in 480p was about half the offset in 1080i. The 1080i photo was at 1:1 scale, so scaling alone does not explain it. | Console | c710, c711, c712 |
| After the half-pixel fix the owner still reported "the bottom of the letters is still clipped a bit" on 0b3cdcf (before the fix landed). A console look at 09817ce or later is not recorded. Remaining suspect: 480i field interlace with no flicker filter. | Console | c727, c730 |
| A 16-bit frame buffer gives 32 levels per channel. Subtle layers (brush, scratches, scanlines, faint tile) under one colour step show as dither noise or vanish. | Code reading, PCSX2 | c603 |
| On the console, the backdrop corner vignette shows green-tinted bands at the left, right and bottom edges. The GS dither shows as a checker pattern across the blue ground. | Console photo | c726, c727 |
| The vignette was a 16x9 grid of 60 px quads with per-corner alpha. Linear interpolation shows cell seams, and the alpha blend bands in the 16-bit frame. | Code reading | c729 |
| Home light shafts and floor glow show as green/blue moire bands on the console (alpha gradients with dither in a 16-bit frame). | Console photo | c728 |
| Background stripes looked bad on the console and were removed. | Console | c709, c726 |
| Edge anti-aliasing (AA1) was not shipped. PCSX2 hardware renderers ignore AA1. Whether AA1 multiplies or replaces vertex alpha is not confirmed. | PCSX2 | c613 |
| The GIF can be in a stale state at the first PATH2 (VIF DIRECT) transfer. The first chain then never completes. Reset the GIF (GIF_CTRL reset bit) after the VIF1 reset. | PCSX2 | c638 |
| StartVif1 did not set D_CTRL, D_PCR, D_SQWC, D_STAT or VIF1_ERR. The SDK's own GS users reset these. The launcher now resets the DMAC as the SDK does and clears the DMAC suspend bit. | Code reading | c686, c690, c691 |
| PMODE must be on before the first DMA chain, and every VIF1/GIF wait must be bounded. Otherwise any stall is a black screen with no sign. The launcher bounds waits at 2 s and sets a magenta BGCOLOR on a stall. DISPLAY1 must be written for the stall colour to fill the screen. | Code reading | c686, c690, c691 |
| CLAMP mode 2 (not 3) is the correct region clamp. `cfc2` read of VPU_STAT works. | PCSX2 | c636, c638 |
| One frame of the Apps grid was about 12,048 GS register writes before baking and partial caching; 7,857 after. Home: 8,834 to 4,360. | Host count | c613 |
| A 6,144-vertex open icon mesh costs about 84 percent of a frame in PCSX2 (lower bound) and drops Home to 57 fps. Console cost not measured. | PCSX2 | c732 |

## GS memory (VRAM)

VRAM is 512 pages of 8 KB (4 MB).

| Item | Pages | Source |
|---|---|---|
| One 960x540 32-bit buffer | 255 (15 x 17 pages) | c604 |
| Two 960x540 32-bit buffers | 510, leaves 2 pages | c604 |
| Two 960x540 16-bit buffers | 270 | c607, c613 |
| One .icn texture (128x128, 16-bit) | 4 (32 KB) | c607 |
| 16-bit depth buffer at 960x540 | 135 | c607 |
| Budget on 2026-12-12 (16-bit): frame buffers 270, fonts 30, colour table 1, baked chrome 52, free 159 | | c613 |
| Two 1280x720 16-bit buffers take 3.7 MB of the 4 MB. The 720p mode uses 640x720 buffers. | | c683, c687 |

The 2026-12-12 budget predates the video modes and large-icon work. A current page count is not recorded.

## Memory cards (rom0:MCMAN)

| Fact | Measured on | Source |
|---|---|---|
| `getstat("mc1:/")` through rom0:MCMAN returns -11 for a port with no card. PCSX2 returns ENXIO, ENODEV or EFORMAT instead. The monitor now treats 11 as "no card" (`MONITOR_ERROR_NO_CARD`). | Console | c713, c714, c715 |
| The card driver `close()` returns a positive number on success. Code that treats non-zero as failure fails every card copy. | PCSX2 | c689 |
| The card driver has 3 file handles. A stepped copy or a 1 Hz probe that holds a handle can starve card-to-card copies. | PCSX2 | c636, c668 |
| Two unserialised callers into rom0:MCMAN (the IOP monitor's getstat poll and the EE worker's `mcGetInfo`) stall the IOP. At maximum rate the IOP dies within seconds (4 of 8 builds stalled, one DMA error, one wrong listing). With one owner or a lock: 0 failures in 27 runs. The launcher now has one owner (the IOP monitor) and does not load rom0:MCSERV. | PCSX2 | c692, c693 |
| The monitor imports two mcman exports (McGetMcType, McGetFreeClusters) by run-time lookup through loadcore, because static import was checked only on the SCPH-79001 BIOS. | Code reading | c693, c696 |
| Card timestamps are JST. The launcher converts them to console local time. | PCSX2, code reading | c695, c698 |
| Copy-protected card entries have mode bit 0x08: 0x1F file, 0x2F folder. | PCSX2 | c699 |
| An MMCE card in slot 1 behaves as an ordinary memory card with rom0:MCMAN. | Console | c713 |
| The owner's card (MMCE) listed 16 entries at `mc0:/` and held 26 apps. | Console | c713 |
| rom0 SIO2MAN and PADMAN (c706) and rom0 MCMAN (c713, c730) load without problems under ps2link on the rig. | Console | c706, c713, c730 |
| mmceman 2.1 (sdk-world) imports `iomanx`, which neither the ps2link IOP nor a reset IOP has. With the SDK `iomanx` loaded first it loads (id > 0, ret 0) next to rom0 SIO2MAN and MCMAN; it does not need the SDK `sio2man`. | Console, PCSX2 | 2026-12-13 |
| With mmceman loaded, `mc0:/` still lists, `mmce0:/` lists the SD card of the owner's MMCE in slot 1, and `mmce1:/` fails to open with no MMCE in slot 2. | Console | 2026-12-13 |
| With the ROM SIO2MAN, mmceman installs no SIO2 locks: it hooks SIO2MAN only if the library version is above 1.1. The pads then fail on the console. The SDK `sio2man` (2.7), `padman` and `mcman` (2.3) fix it (a657bf8). The monitor binds to the free-space exports of `mcman` 2.3. | Console, source reading | 2026-12-13 |
| An MMCE probe holds the SIO2 bus. A probe on a port without an MMCE lasts until a timeout. With several hundred folders on the SD card, the pad is late while the MMCE scan runs and while Apps reads icons from the SD card. Probes only after a card arrives, at most 3 (542539f), made it better, but scrolling Apps stays slow. | Console | 2026-12-13 |
| The memory card throughput was not measured. MagicGate cards are 2 Mbit/s nominal (250 KB/s ceiling). | Not measured | plan |

## USB, BDM and file I/O

| Fact | Measured on | Source |
|---|---|---|
| usbd, bdm, bdmfs_fatfs, usbmass_bd and the monitor IRX load on top of ps2link with no hang (launcher argument `keep-iop storage`). The USB stick mounted as `usb0p1` fatfs. | Console | c713 |
| The owner's 123 GB SanDisk USB stick (FAT32) listed 34 entries at `mass:/` and held 28 apps. | Console | c713 |
| Earlier (2026-10-11) a test ELF that loaded usbd/bdm/bdmfs_fatfs/usbmass_bd with SifExecModuleBuffer under ps2link hung the console. It needed a power cycle. | Older test | older test |
| `mass:` returns extended mode bits (0x2007 file, 0x1007 folder) and the extended dirent layout (name at offset 0x40). libc `stat` and `readdir` misread these, so `S_ISREG`/`S_ISDIR` and `DT_DIR` are false. The launcher decodes the mode itself (`Storage::KindOfMode`). | PCSX2 probe | c698, c699 |
| libc `statvfs` returns ENOSYS on every device. | PCSX2 | c699 |
| Loading iomanX.irx makes its legacy ioman hook convert dread/getstat for extended devices to the old layout. With the launcher's extended reads, USB listings break. Cost of iomanX alone: +11,136 bytes ELF, +3,840 packed. iomanX is not loaded. | PCSX2 | c702, c705 |
| bdmfs_fatfs registers "mass" with the ROM ioman through AddDrv (ioman export ordinal 20). Wrapping AddDrv in the monitor gives the device pointer, and its devctl (`USBMASS_DEVCTL_GET_FREE_SIZE`, `GET_TOTAL_SIZE`) returns a u64 byte count under the driver lock. | PCSX2 | c705, c723 |
| On FAT32 with an unknown FSINFO free count (or FAT16), the first free-size devctl scans the whole FAT under the driver lock: 5.5 s for a 1 GiB image in PCSX2. USB is blocked during the scan. The cost on the console (USB 1.1 full speed, 123 GB stick) is not measured. | PCSX2 | c702, c723 |
| The 128 MiB test image showed 129,160,192 bytes free through the devctl, equal to the image's real free space. | PCSX2 | c723 |
| Names with non-ASCII characters show as their 8.3 alias. This is in the driver. | PCSX2 | c700 |
| `fioRemove` falls through to mkdir in the rom0 FILEIO handler: deleting a file leaves a folder with its name. Affects every device. `sbv_patch_fileio` fixes it and is applied. | PCSX2 | c660, c668, c672 |
| These devices have no rename for files across the SDK fio path. Rename was first built as copy then delete. | Code reading | c652 |
| FatFs does not change a directory's time when a child is created or deleted. A directory time does not prove an unchanged subtree. | Plan, source reading | plan |
| A USB 1.1 mass-storage read has a fixed per-command cost. The BDM cache reads 4 KiB blocks into a 128 KiB cache. | Plan, source reading | plan |

## host: and ps2link

| Fact | Measured on | Source |
|---|---|---|
| The launcher's IOP reset removes ps2link. The rig link and log stop after the reset. The console then needs a power cycle before the next rig run. | Console | c681, older test |
| An open on the ps2link host driver can wait with no end. host: is not probed; the Host device exists only if argv[0] starts with `host:`. | PCSX2 | c660 |
| After the IOP reset, host: opens fail with errno 19. Treat this as "device gone". | Code reading | c686 |
| With no `launcher.cfg` beside the ELF on host:, the read fails with errno 5. The launcher counts this as a failed read, so settings are never saved on a first host run. | PCSX2 | c707, c724 |
| `libc io_to_posix_time` gives wrong host dates. The launcher calls `fioGetstat` directly. | PCSX2 | c698 |
| The rig serves host: only while the ps2rig run timer is active. After the timeout, Host shows "not readable". Use a long `--timeout` when Host matters. | Console | c715 |
| A program started by the rig that returns from main reboots the console. Rig test programs must print the exit marker and call `SleepThread()`. | Older test | older test |

## IOP, SIF and DMA

| Fact | Measured on | Source |
|---|---|---|
| The first file I/O call binds to the IOP. Two threads making it at the same time crash in the SIF RPC end handler. Make one open on the main thread before any worker starts. | PCSX2 | c589 |
| SifCallRpc send and receive buffers must be 64-byte aligned and own whole cache lines (EE and IOP sides). Unaligned stack buffers corrupt neighbouring data in both directions. | Older test (PCSX2 and console) | older test |
| SifExecModuleBuffer needs `sbv_patch_enable_lmb()` first; without it the call reports success and the module does not load. | Older test | older test |
| IOP-to-EE DMA reply buffers on the stack must own whole 64-byte cache lines. Unaligned reply buffers caused hangs and corrupt stat/readdir. | Older test (PCSX2) | older test |
| The IOP monitor called `sceSifSetDma` with interrupts enabled (review finding, fixed). | Code reading | c668 |
| The packet buffer was rewritten and flipped without a wait for the GIF transfer (review finding, plausible, hardware-relevant). | Code reading | c621 |
| `sceCdInit` on the frame thread blocks it; it now runs on the worker. The console region read is an RPC and is kept off the frame thread. | Code reading | c686, c687 |
| A worker stack of 64 KB overflowed with a ~70 KB temporary (OperationPlan): the EE jumped to an unaligned address. | PCSX2 | c689 |

## Program launch

| Fact | Measured on | Source |
|---|---|---|
| Apps launched from memory card and USB run on the console, including apps that need the current working directory. | Console | c714 |
| The SDK elf-loader2 reads the whole ELF on the EE, resets the IOP, loads rom0 SIO2MAN/MCMAN/MCSERV, relocates through a stub at 0x84000, flushes caches and calls ExecPS2. A program started from USB must load its own USB modules. | Source reading | c599 |
| An AthenaEnv app started from `mmce0:` shows a broken screen (horizontal lines). The loader resets the IOP before the app starts, thus `mmce0:` does not exist for the app. Likely cause, not confirmed. The app was not tried from USB. Deferred. | Console | 2026-12-13 |
| elf-loader2 checks the entry point but not segment address ranges; its truncated-file check compares the offset only. The launcher checks every load segment is inside the file and inside 0x100000..32 MB, and the entry is inside a segment. | Source reading | c599 |

## Boot timing

| Stage | Console | PCSX2 | Source |
|---|---|---|---|
| GS ready | 3 ms | | c711 |
| First frame | 218 ms (keep-iop 480i); 233 ms (keep-iop storage) | about 240 ms (2026-12-12 build); 322 to 324 ms (packed builds) | c610, c676, c691, c711, c713 |
| Input ready | 253 ms | | c711 |
| Boot device ready | 369 ms (keep-iop storage) | | c713 |
| IOP reset | not measured (keep-iop skips it) | 70 ms | c610 |
| Module loads | not measured | pad 15, cards 23, USB 18 ms | c610 |

PCSX2 does not model IOP reset or module load time, and GS uploads are instant there (c610). Console timings with a normal start (IOP reset) are not recorded.

## ELF size and packing

| Fact | Source |
|---|---|
| Stripped launcher.elf 1,654,396 bytes; LZMA-packed 379,008 (2026-12-12). | c676 |
| Draw list buffer allocated at start and the libc++abi demangler dropped: 968,528 / 337,424 packed. | c678 |
| At 950808d: launcher.elf 1,003,472, packed 355,744. | c732 |
| -Os instead of -O2: 7 percent smaller packed. Kept -O2. | c677 |
| LTO fails at link: lld rejects the embedded IRX and libc++/libunwind objects next to LTO objects. Needs toolchain support. | c678 |
| The 14 font atlases (4 bpp) are 169,984 bytes raw, 82 percent empty pixels, about 30 KB after LZMA. | c679 |
| Run-time .bss about 7.6 MB on 2026-12-12 (4 MB icon cache). Large-icon work sized icon memory per icon and removed about 4.2 MB of static BSS. | c678, c732 |
| Cause of the packed hang through ps2link: ps2link starts the ELF as a thread with its args block in a0, so the kernel holds no launch arguments. The stub passed argc 0 to ExecPS2, and the payload's `__start` then read a0 as an args pointer and hung before main. Colour markers on the console showed the stub reach ExecPS2 and the payload reach its entry. Fix: tools branch `ps2pack-ps2link-args` (3cd4c15) copies ps2link's args when the kernel has none. packcheck packed with it passes through ps2link with the right argv0, and the packed launcher (362,320 bytes) starts and runs through ps2link. | Console | 2026-12-13 |
| A 77 KB packed test program (`scratch/packcheck`, 3 MB bss) also hangs through ps2link: ps2link loads it at 0x1cefa10, starts 0x1d0001c, and nothing prints; ping still answers. The fault is in the stub under ps2link, not in the launcher. ps2link itself (packed, payload 0x94000 to 0xf4220) does not overlap a payload at 0x100000. | Console | 2026-12-13 |
| The packed ELF (ps2pack stub entry 0x1d0001c, payload at 0x1cac080) hangs on the console when started through ps2link: black screen with signal, console still answers ping. The same file boots in PCSX2. The unpacked ELF works on the console. The stub already calls FlushCache 0 and 2. Suspect: the stub calls SetupThread and ExecPS2 from inside a ps2link thread. Cause not confirmed. | c731, c733 |

## Disc (cdfs)

| Fact | Measured on | Source |
|---|---|---|
| Build `b57c657` (audit fixes: MMCE probe on the worker, monitor priority 48, table write order, aligned 4 KiB reads, heap sort): from ps2link the disc shows with its title and reads. A disc probe that also lists the root, reads the start of `SYSTEM.CNF` and checks the disc type again after the probe (not on main) found no disc on the console, but works in PCSX2. The cause is not found: the launcher IOP reset cuts the ps2link log. | Console | 2026-12-14 |
| With the same audit fixes, the MMCE SD card lists and copies, and the controller answers during the copy. | Console | 2026-12-14 |
| Started through FMCB or ps2link, the launcher reads discs every time. Started as a memory card system update, the disc reads only sometimes and does not always spin up. The update starts before the console menu does its drive init. The missing init is not identified (candidates: `sceCdInit(SCECdINIT)`, `sceCdBootCertify`). | Console | 2026-12-14 |
| The SDK `cdfs` reads ISO 9660 discs of type PS1 CD, PS2 CD, PS2 DVD and DVD video. It checks the tray with `sceCdTrayReq(SCECdTrayCheck)`, which clears a flag of the drive, thus the monitor reads only `sceCdGetDiskType`. | Source reading | 2026-12-13 |
| `cdvdman` refuses reads of a disc that does not match the media mode of `sceCdMmode` (CD or DVD). `cdfs` does not set it. PCSX2 does not check it. The monitor sets it from the disc type before it opens the disc (not yet checked on the console). | Source reading | 2026-12-14 |
| `cdfs` does not set the time of a directory entry. The monitor sends 0 for disc entries. | PCSX2 | 2026-12-13 |
| PCSX2 gives a disc type of 0xFF (illegal) when it cannot find `SYSTEM.CNF` in the image, and 0x12 (PS2 CD) for an image with `BOOT2` in `SYSTEM.CNF`. | PCSX2 | 2026-12-13 |
| `LoadExecPS2` with the `BOOT2` path starts a PS2 disc program. An IOP reset before the call works only if `SifInitRpc` runs again after the reset. Without it, the loader stops after it reads the ELF. With the reset and `SifInitRpc`, a PS2 game starts from Home on the console. | PCSX2, console | 2026-12-14 |
| While a disc spins up, `sceCdGetDiskType` can give another type for single polls, so the disc showed, went away and came back. The monitor now acts on a type only after 4 polls in a row with the same type (about 1 s), and the disc stays steady. | Console | 2026-12-14 |
| `LoadExecPS2("rom0:PS1DRV", 1, {BOOT})` starts a PS1 disc from ps2link. From the launcher, with its IOP modules still polling the drive and the SIO2, the same call stopped with the last frame on the screen. The launcher now resets the IOP and waits for the drive first, and the PS1 game starts from Home. | Console | 2026-12-14 |

## Save icons (.icn)

Measured from files read off the owner's memory card with the read-only dump program in `scratch/mcdump` (files in `scratch/mcdump/files`).

| Fact | Source |
|---|---|
| `mc0:/BOOT/BOOT.icn`: 1,320 vertices, 1 shape, 1 animation frame, 49,420 bytes. | c730, Host decode |
| `mc0:/PS1_DKWDRV/list.icn`: 324 vertices, 1 shape, 1 frame, 15,710 bytes. | c732, Host decode |
| On the owner's card, 10 of 11 icons exceeded the old 1,024 vertex limit (BOOT, NEUTRINO, OSDMENU, SYS_FMCB-CFG, FMCBD-1.953, FMCBD-1.966, four EXEC-SYSTEM/PS2BBL icons). The limit is now 6,144; 6,144 is a guess, not a measured maximum. | c713, c725, c732 |
| Header: magic 0x00010000, texture type 0x0E, then per vertex one int16 x,y,z,w position per shape (w = 1024), int16 normal, int16 UV (0..4095), RGBA8 colour. Position y is negative upward (file y points down): DKWDRV y -16831..-3344, BOOT y -16269..-4074, base near y = 0. An offline render that maps screen_y = +icon_y draws both icons upright with readable text. | Host decode (`scratch/mcdump/icn.py`), c734 |
| Texture type 0x0E is RLE-compressed: u32 byte size, then u16 codes. A code >= 0x8000 is followed by 0x10000 - code literal texels; a lower code repeats the next texel code times. Result is 128x128 16-bit texels, red in bits 0-4, green 5-9, blue 10-14. Both real icons have the alpha bit clear. | Host decode (`scratch/mcdump/tex.py`) |
| The offline decode renders both icons correctly. The launcher drew DKWDRV as a flat white slab with a teal patch, so the launcher's draw path is wrong. A candidate fix (axis signs y down / z away, light sum clamped to 1.0) is in `scratch/wt/icondiag/headfix`; not verified or committed. | c728, c730, see status.md |
| On the console (main 950808d, unpacked) real save icons show upside down; the placeholder cube is correct. The launcher transform likely negates Y. | c734, c735 |

## EE and VU

Only facts that matter for planned launcher work (VU1 rendering in VCL, compiler flags).

| Fact | Measured on | Source |
|---|---|---|
| The kernel does not save the FPU ACC register across interrupts. ACC chains (mula/madda/madd/msub) are corrupted (1,019 of 200,000 checks). PCSX2 shows 0. | Older test (console, 2026-10-30) | older test |
| `mula a,b; madd 1,c` is not bit-equal to mul.s + add.s; `adda c; madd a,b` is. | Older test (console) | older test |
| VU0/VU1 interlock VF and VI register reads. Q is ready at div issue + 7; MAC flags at + 4. PCSX2 matches. | Older test (console) | older test |
| If the upper and lower instruction of one VU word write the same VF register, only the upper write happens. | Older test (console) | older test |
| VU0 has no EFU; EFU loops must be tested on VU1. In a VIF1 packet use FLUSHE, not FLUSH, when no GS is set up (PCSX2 stalls). | Older test | older test |

## Where PCSX2 differs from the console

| Area | Difference | Source |
|---|---|---|
| MCMAN empty slot | PCSX2 returns ENXIO/ENODEV/EFORMAT; console returns -11 | c714 |
| Texture sampling | PCSX2 hardware renderer hid the text offset; use the software renderer | c710, c730 |
| Video cable | PCSX2 shows every mode; console output depends on the cable | c708 |
| IOP reset and module loads | Not modelled in time | c610 |
| GS uploads | Instant | c610 |
| EE caches | Not modelled (suspected in the packed-ELF hang, not confirmed) | c731 |
| AA1 | Ignored by hardware renderers | c613 |
| FPU ACC across interrupts | Not clobbered in PCSX2 | older test |
| Booting through ps2link | PCSX2 tests start the ELF directly, not through ps2link | c733 |

## Unknown

- The console model and BIOS version of the rig console.
- Console boot time with the IOP reset.
- Console cost of the first USB free-size read on the 123 GB stick.
- Console frame time for large icons and for the Home scene.
- Whether the text clipping is gone on the console after 09817ce.
- Whether 480i works on PAL displays.
- The cause of the packed-ELF hang.
- Memory card read throughput.
