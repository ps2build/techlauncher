# Disc and MMCE plan

This document is the plan for disc drive and MMCE support in the launcher. The owner accepted the recommendation for each question (`plan.md` D66 to D72). Status goes to `status.md`.

## Goal

| Part | Result |
| --- | --- |
| Disc | Files shows the disc as a device. Home and Apps can start the disc. PS2 discs start from `SYSTEM.CNF`. |
| MMCE | Files and app discovery use the SD card of an MMCE through `mmce0:` and `mmce1:`. |

## What exists

| Item | State | Where |
| --- | --- | --- |
| Device ids | `MEMORY_CARD_1`, `MEMORY_CARD_2`, `USB`, `HOST` | `src/Storage/Device.h:7`, table `src/Storage/Device.cpp:7` |
| IOP monitor | 3 slots (card 1, card 2, USB) in a 64-byte table; states ABSENT to REMOVED | `iop/monitor/Protocol.h:5`, `:42`, `:54` |
| Card access | `rom0:SIO2MAN`, `rom0:PADMAN`, `rom0:MCMAN`; the monitor binds to the ROM `mcman` exports | `src/Platform/Iop.cpp:108`, `:116`, `iop/monitor/CardSpace.c:28` |
| MMCE today | An MMCE in slot 1 works as an ordinary card through `rom0:MCMAN` (`mc0:`) | `hardware-findings.md:76` |
| Launch | `elf-loader2` `LoadELFFromFile` only | `src/Platform/Exec.cpp:10` |
| Disc library | `cdvd` is linked. No disc code in `src`. | `ps2.yaml`, `architecture.md:12` |
| SDK modules | `cdfs` (core); `mmceman`, `mmcedrv`, `mmceigr` (world, MIT, IRX only, no EE header) | `packages/core/cdfs`, `packages/world/mmce*` |
| Plan rows | Disc boot PS2 and PS1 is in scope; ESR is dropped; MMCE and MX4SIO are in scope but not built (D7); Start disc has no UI place until built (D24, O10) | `plan.md:46`, `:68`, `:178`, `:303-304` |

## Owner decisions

| # | Question | Options | Recommendation |
| --- | --- | --- | --- |
| Q1 | What does "MMCE" mean for this work? | A: SD card files through `mmce0:`/`mmce1:` (browse, copy, apps). B: A plus card and channel switching. C: A, B plus game ID for auto switch on launch. | A first. B and C after A works on your card. |
| Q2 | How does an MMCE show in the rail? | A: one more row "MMCE 1 SD" next to "Memory card 1". B: replace the memory card row. | A. The emulated card stays a normal card. |
| Q3 | Where does "Start disc" go? | A: a fixed first pin on Home while a disc is in the tray. B: a row in Files on the disc device. C: both. | C. Home shows the disc like a pin; Files shows `SYSTEM.CNF`. |
| Q4 | PS1 discs | A: start through `rom0:PS1DRV`. B: show only, no start. | A. |
| Q5 | DVD video discs | A: start the DVD player (`rom0:DVDPLAYER` or `dvdplayer` in the ROM, model-dependent). B: show "DVD video" and nothing else. | B for now. |
| Q6 | App discovery on a disc | A: walk the disc for ELF files like USB. B: no walk; the disc is one app. | B. A disc walk is slow and seldom useful. |
| Q7 | MX4SIO in the same work | A: yes, it shares SIO2 rules with MMCE. B: later. | B. Plan the SIO2 module set so that MX4SIO fits later. |

## Design

### Device model

| Change | Detail |
| --- | --- |
| New ids | `DISC` (label "Disc", root `cdfs:/` or `cdrom0:\` per step 4), `MMCE_1`, `MMCE_2` (roots `mmce0:/`, `mmce1:/`). Optional rows (listed only while ready). |
| Device info | Add `IsWritable` (false for the disc) and a kind (card, block, disc, mmce, host). File operations and the cache write read `IsWritable`. |
| Monitor | `MONITOR_DEVICE_COUNT` goes from 3 to 6. The table grows from 64 to 112 bytes; keep a multiple of 16 for the DMA. Disc slot: poll `sceCdGetDiskType` and the tray state; READY only for a readable disc type. MMCE slots: probe `mmce0:`/`mmce1:` with `getstat`/`dopen` like USB. |
| Disc type | Keep the disc type (PS1 CD, PS2 CD, PS2 DVD, DVD video, unknown) in the slot. Use one of the 2 reserved words. |

### Modules

| Module | Source | Load | Risk |
| --- | --- | --- | --- |
| `cdfs` | sdk-core | At start, embedded. Gives long names on the disc. | Low |
| `iomanx` | sdk-core | At start, embedded, before `mmceman`. | mmceman imports it; no IOP image has it (step 1). |
| `mmceman` | sdk-world | At start, embedded, after `rom0:SIO2MAN`, `rom0:MCMAN` and `iomanx`. | Step 1 passed on the console with the ROM SIO2 set. |
| `mmcedrv`, `mmceigr` | sdk-world | Not used. They are for game loaders. | None |

### Launch

| Target | Steps |
| --- | --- |
| PS2 disc | Read `cdrom0:\SYSTEM.CNF`, take the `BOOT2` path. Stop services as for an ELF (`src/Launch/Launch.cpp:15`). Reset the IOP. Call `LoadExecPS2(boot2, 0, NULL)`. |
| PS1 disc | Read `BOOT` from `SYSTEM.CNF` (or `PSX.EXE` if there is no file). Call `LoadExecPS2("rom0:PS1DRV", 1, args)` with the boot path. Passes on the owner's console; other ROM versions are not checked. |
| Errors | No disc, a tray that is open, a disc that is not readable, no `SYSTEM.CNF`: show the error in the strip and stay in the launcher. |

`Platform::StartDisc` goes next to `StartElfProgram` (`src/Platform/Exec.h`). The kernel call is the point of no return,
as for the ELF loader.

## Steps

| Step | Work | Proof |
| --- | --- | --- |
| 1 | MMCE spike: load `mmceman` with the current ROM SIO2 set; list `mmce0:/`. If it fails, load the SDK SIO2 set and check cards, pads and the monitor. | Console with your MMCE in slot 1. Log of the module load codes and a listing. |
| 2 | Device model: new ids, `IsWritable`, kind; rail rows; host tests for the table and for the rules that read `IsWritable`. | Host tests. PCSX2: no change for mc and USB. |
| 3 | Monitor slots for MMCE; Files browse and copy on `mmce0:`; app discovery on the SD card. | Console. PCSX2 has no MMCE. |
| 4 | Disc slot in the monitor (type, tray); Files browse through `cdfs`, read only. | PCSX2 with a PS2 ISO (`-batch` with a disc image). Console with a disc. |
| 5 | `SYSTEM.CNF` parse (host tests with sample files); Start disc for PS2; the Home pin and the Files row (per Q3). | Host tests. PCSX2 ISO boot. Console. |
| 6 | PS1 start (per Q4). | Console with a PS1 disc. PCSX2 cannot run PS1 discs this way. |
| 7 | Docs: `architecture.md` device rows, `plan.md` decisions, `status.md`. Done 2026-12-14. | Review. |

## Risks

| Risk | Effect | Action |
| --- | --- | --- |
| `iomanx` from the SDK next to the ROM `ioman` | Its legacy hook converts dread/getstat of extended devices to the old layout, and USB listings broke in an earlier test (`hardware-findings.md`, c702, c705). | Step 3 makes the monitor read USB the way iomanx returns it, or calls iomanx directly, and retests USB. |
| The ROM `cdvdman` and `cdfs` in parallel with the monitor | A slow disc spin-up can block an IOP thread. | Poll the disc in its own monitor thread, as the USB poll does. |
| `rom0:PS1DRV` arguments differ per ROM | PS1 start fails on some models. | Test on your console; log the ROM version (`Iop.cpp:57` reads `rom0:ROMVER`). |
| DMA table size change | EE and IOP must agree. | Change `Protocol.h` once; host test the size. |
