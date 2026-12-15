# Status

State of the techlauncher work on 2026-12-14. This file is the canonical list of merged work, in-flight branches, open findings, open questions and remaining plan items.
Decisions are in the plan. Hardware facts are in [hardware-findings.md](hardware-findings.md). `cNNN` is comment NNN on Windshift ticket PS2-264.

## Repository

| Item | Value |
|---|---|
| Local clone | `D:\_PLATFORMS\PLAYSTATION\PS2DEV\launcher` |
| Remote | `git@github.com:ps2build/techlauncher.git` (private) |
| `main` and `origin/main` | 950808d "Merge ps2-264-large-icons" (pushed) |
| Stash on `main` | `stash@{0}` "rig diagnostic stages (uncommitted)". Replaced by the `keep-iop` argument (c687). Can be dropped after the owner agrees. |
| Shareable builds | `D:\_PLATFORMS\PLAYSTATION\PS2DEV\builds\techlauncher-950808d-unpacked.elf` (works on the console). `techlauncher-09817ce.elf` is packed and hangs on the console (c731). |
| Licence file | None in the repo. MIT is provisional (c665, c666). |

## Merged on main

`git log --first-parent main`, oldest first. All dates 2026-12-12 or 2026-12-13.

| Commit | Subject | What it brought | Source |
|---|---|---|---|
| fe31f91 | Add launcher prototype | First commit: GS/GIF renderer, fonts, Home, Apps, Files, Settings, Help, Options menu, pins, launcher.cfg, IOP monitor, discovery cache, icon rendering, host: device, Apps device filter | c589 to c666 |
| 1f288b4 | Merge ps2-264-fix-merge-review | Six high review findings, broker timeout and quarantine, card directory mode, card delete fixed | c668, c672 |
| cfb38d8 | Merge ps2-264-debug-input-script | `host:input.script` pad playback for screen checks | c672 |
| 0184f89 | Remove L2 R2 from Tools | Up/Down only in side lists | c669 |
| 150fcf8 | Match PS5 keyboard shortcuts | On-screen keyboard: Square delete, Triangle space, L1/R1 cursor, L2 shift, L3 symbols, R2 or Start done | c671 |
| b85e41c | Merge ps2-264-rehome-tools | Tools section removed; Console info and Power off under Settings; hex viewer from the Files menu | c670, c674 |
| 4edbe1d | Reset row on group change | Review fix: Settings row reset, menu row limit 10 | c674 |
| fe6accc | Merge ps2-264-fix-small-defects | Confirm body text, failure reasons, per-screen Help, Apps empty state, log noise | c673, c675 |
| b14d892 | Skip unavailable devices in rail | Files rail Up/Down skips devices that are not ready | c676 |
| 267c6d7 | Pack the launcher ELF | `pack: true` | c676 |
| dc6af57 | Allocate draw list at start | Draw list on the heap; demangler stubbed | c678 |
| dda2d0c | Merge ps2-264-animations | `src/Motion` package; all frame-counted timing removed | c686, c688 |
| 3f4e6b9 | Merge ps2-264-video-modes | 1080i, 720p, 480p, 480i, 576i; Keep/Revert; hardware hardening; `keep-iop` argument | c687, c690, c691 |
| 69c1dd7 | Merge ps2-264-fix-card-write | Card copy fixed (positive close), stack overrun fixed, readout fit | c689, c692 |
| d5a7ad9 | Merge ps2-264-card-owner | IOP monitor is the only idle MCMAN caller; free space from the IOP | c692, c693, c696 |
| 3ded82a | Merge ps2-264-settings-groups | Display > Icon animation row | c695, c696 |
| f666b16 | Merge ps2-264-review-leftovers | Deferred review findings; pin identity across reorder | c698, c699 |
| b1d2e01 | Merge ps2-264-storage-dates | Host dates, card JST dates, mode decoding for mass:, protected card entries | c698, c699 |
| 51365ef | Merge ps2-264-small-fixes | Pin reorder test, Apps menu rows follow the filter | c700 |
| c1cd437 | Merge ps2-264-files-sort | Sort row in the Files menu, `sort=` key | c703, c704 |
| f72a0de | Merge ps2-264-settings-display | Picture position row, Icon animation Off stops turning, "About this console" | c703, c704 |
| 4f9dae3 | Merge files sort fixes | Listing update counter, SortCarry wrap, commit sort on launch | c709 |
| 0cb8750 | Merge settings display fixes | Stored position before first frame with a mode argument, clamp before step | c709 |
| 107c282 | Merge ps2-264-faster-navigation | Navigation motion durations halved; confirmed on the console | c712, c716 |
| ff15d03 | Merge ps2-264-rig-storage-trace | MCMAN -11 is "no card"; `keep-iop storage` rig argument | c713, c714, c715 |
| 0b3cdcf | Merge ps2-264-console-feedback | 480i default, Triangle fallback 480i, stripes removed, Video row applies on Cross | c709, c722, c724 |
| 09817ce | Merge ps2-264-text-on-hardware | Half-pixel UV offset on textured sprites | c710, c730 |
| 950808d | Merge ps2-264-large-icons | Vertex limit 6,144, per-icon memory, icons over 2,048 vertices draw only when focused | c732 |
| see `git log --first-parent main` | Merge ps2-264-disc-mmce | Disc device, Home disc entry with title ID, PS2 and PS1 disc start, MMCE SD browse; also all ps2-264-icon-culling commits (icon culling, floor reflections). Independent check 2026-12-14: 9 findings, 5 fixed, 2 were no-ops, 1 deferred (below), 1 not applicable. Independent check of the bus, cache, speed and size commits 2026-12-15: 4 findings fixed (copy read size came from the destination device, MMCE probe count, stale docs, self include); these fixes have no console run. Console: steady disc, title ID, PS2 and PS1 start. | D66 to D78 |

Host tests on 950808d: Icon 33,678, IconRender 172, AppCache 10,333, Tests 2,991, VideoMode 0 failures, all others pass (c732). Build has zero warnings.

## Worktrees under `scratch/wt`

All worktrees belong to the `launcher` repository. Show the commits a branch adds with `git -C <worktree> log main..HEAD`.

### In flight (not merged)

| Branch | Worktree | Base | Last commit | Purpose | Verification | Left to do | Source |
|---|---|---|---|---|---|---|---|
| ps2-264-usb-free-space | `scratch/wt/usbspace` | ff15d03 | 174b541 "Defer first USB size read" (8 commits) | USB free space on the rail and in the room check, without iomanX: the monitor wraps ROM ioman AddDrv and calls the mass device's devctl | Round 1 (178c1fb): "not safe to merge", 2 medium (stale size refuses a valid copy for 10 s; first read scans the whole FAT under the driver lock). Fix round committed (5e162a1, 459fcd1, 174b541): fresh size before the room check, first read deferred until idle, read duration logged. Round 2 (2026-12-15, source review after the merge of main, 0525b8d): not safe to merge. The stale size is fixed. Medium: no code skips a large volume with an unknown FSINFO count, so the first read scans the whole FAT under the driver lock and a listing in that time fails after 12 s (`iop/monitor/UsbSpace.c` `usb_space_read`). Medium: the idle test does not see EE file operations, so the scan can start during a copy (`iop/monitor/Monitor.c` `serve_usb_size`). Medium: a size request that the IOP cannot serve sets the size to unknown until the stick is removed, and the room check is then skipped (`answer_usb_request`). Low: a replug in less than 2 s keeps the size of the old stick. | Fix the round 2 findings and verify them; console run with the 123 GB stick to measure the read time | c705, c723 |
| ps2-264-remove-vignette | `scratch/wt/novignette` | 0b3cdcf | b52cb0d "Remove backdrop vignette" | Remove the vignette | Builds, zero warnings | Set aside by the owner ("I like the vignette"). Do not merge unless the smooth vignette fails. | c727, c729 |

### Other in-flight work outside branches

| Work | Location | State | Left to do | Source |
|---|---|---|---|---|
| Real save icon drawing (DKWDRV draws as a white slab) | `scratch/wt/icondiag` (plain copies, not a git worktree): `head` = source at 950808d, `headfix` = candidate fix, `probe2` = host probe and `fix.diff`, `caps` = PCSX2 captures | Candidate fix in `headfix`: file axis signs changed to y down and z away (`AXIS_SIGNS {1, 1, -1}` in `src/Storage/IconAsset.cpp`) and the summed light clamped to 1.0 per channel in `src/Ui/IconMesh.cpp`. Not verified, not committed, no branch. | Owner decision c733: draw real icons with plain rotation only, no custom view matrix (custom framing only for the placeholder cube). Console report c734/c735: real icons show upside down; an offline render with screen_y = +icon_y draws both dumped icons upright. Make a branch from main, apply the fix and the decision, check against `scratch/mcdump/files` decodes, independent verify, console look. | c728, c730, c733 |
| ps2pack hang on the console | Tools repo (git.techwritescode.dev/ps2/tools). Branch `ps2-264-pack-cache-flush` was named for this work; it does not exist in the local clone `clean/tools` (only `main`). | Analysis only. Cache flush ruled out (stub already calls FlushCache 0 and 2). Suspect: stub calls SetupThread and ExecPS2 from inside a ps2link thread. Nothing built. | Reproduce through ps2link in PCSX2 or on the console, fix in the stub, verify on the console | c731, c733 |
| IOP-side app discovery | Not started | Queued after usb-free-space and large-icons | Walk folders and read icon.sys/title.cfg in the monitor, ship packed batches; .icn stays EE-side, fetched lazily | c725 |
| Handoff docs | `scratch/wt/handoff`, branch ps2-264-handoff-docs | This documentation | | c733 |

### Merged (kept for reference)

| Worktree | Branch | Merged as |
|---|---|---|
| `bigicons` | ps2-264-large-icons | 950808d |
| `cardowner` | ps2-264-card-owner | d5a7ad9 |
| `cardwrite` | ps2-264-fix-card-write | 69c1dd7 |
| `consolefb` | ps2-264-console-feedback | 0b3cdcf |
| `filesmodes` | ps2-264-files-sort-display | No commits; superseded by ps2-264-files-sort (c695) |
| `filessort` | ps2-264-files-sort | c1cd437, 4f9dae3 |
| `motion` | ps2-264-animations | dda2d0c |
| `navspeed` | ps2-264-faster-navigation | 107c282 |
| `reviewleft` | ps2-264-review-leftovers | f666b16 |
| `rigdiag` | ps2-264-rig-storage-trace | ff15d03 |
| `settingsdisplay` | ps2-264-settings-display | f72a0de, 0cb8750 |
| `settingsgroups` | ps2-264-settings-groups | 3ded82a |
| `small` | ps2-264-fix-small-defects | fe6accc |
| `smallfix` | ps2-264-small-fixes | 51365ef |
| `storagedates` | ps2-264-storage-dates | b1d2e01 |
| `textfix` | ps2-264-text-on-hardware | 09817ce |
| `tools` | ps2-264-rehome-tools | b85e41c |
| `video` | ps2-264-video-modes | 3f4e6b9 |
| `verify_co` | detached at 77eff0d | Verifier checkout for card-owner |

The other folders in `scratch/wt` (`*_run`, `caps`, `shots`, `ht*`, scripts) are test run outputs and scratch scripts, not worktrees.

## Open findings not fixed

| Finding | Severity | Where | Source |
|---|---|---|---|
| The disc retry work (back-off after 5 failed mounts, content check of the root and `SYSTEM.CNF`, title read retry) is on `ps2-264-disc-retry`, on top of `ps2-264-disc-mmce`. Do not merge it before a console test is good: on the console the disc did not read with its first commit (PCSX2 is good), and the second commit has no console result. Resume with a build that shows the probe steps on the screen, because the IOP reset cuts the ps2link log. | High | `iop/monitor/Monitor.c` `probe_disc`, `src/Storage/DiscInfo.cpp` | Console 2026-12-14 |
| Started as a memory card system update, the disc reads only sometimes and does not always spin up (FMCB and ps2link are good). The launcher misses a drive init that the console menu does. Deferred until the memory card update release. | Medium | IOP start, `iop/monitor/Monitor.c` `poll_disc` | Console 2026-12-14 |
| A slow or failing `SYSTEM.CNF` read on the disc blocks the worker tick, and with it a power-off request, until cdfs gives up (up to 32 retries). Needs a time limit on the read or a skip while power off is pending. | Low | `src/Storage/DiscInfo.cpp`, `src/Storage/LaunchCheck.cpp` | Disc review 2026-12-14 |
| Large icons: a 6,144-vertex mesh costs about 84 percent of a frame in PCSX2 and drops Home to 57 fps | Medium | Icon draw | c732 |
| Large icons: Apps draws tiles in order from one shared vertex budget, so after a large focused icon the later tiles fall back to cubes | Medium | Apps | c732 |
| Large icons, lows: 6,144 is a guess; fixed 526 KB retry buffer although the size is known; no slack for oversized compressed textures; moved-from IconBytes keeps stale fields; stale comment; nothrow new costs about 2.5 ms on failure; ViewIconAsset offset alignment unchecked; negative light value cast to u8 (IconMesh.cpp:218) | Low | Icons | c732 |
| Triangle held at boot also opens the options menu (held buttons arrive as a press on the first pad read) | Medium | Input | c724; fix in ps2-264-folder-rename ("Gate buttons held at boot"), not verified |
| Cross on the Video row with nothing pending stores the active mode silently: no feedback | Low | Settings | c724 |
| Keep on a mode equal to the stored one may write the config again (code reading) | Low | Settings | c724 |
| Host chip label thin | Low | Files path track | Named in the handoff request; no ticket comment or scratch file describes it. Details unknown. |
| First run on host: with no launcher.cfg: the read fails with errno 5, counts as a failed read, so settings are never saved | Low (PCSX2 host only) | Config.cpp:90 | c707, c724 |
| If the later config read fails or gives 0,0, the picture keeps the boot-time position while the row shows 0,0 | Low | Main.cpp:88, Appearance.cpp | c707 |
| A pending Video row value has no visual cue beyond the "Apply" hint | Question | Settings | c722 |
| Home light shafts and floor glow band in the 16-bit frame on the console | Medium | HomeScene | c728 |
| Real save icons draw wrong (see in-flight table) | High | Icons | c728, c730 |
| Real save icons (icon.sys/.icn) draw upside down on the console; the placeholder cube is correct. Icon Y is negative upward, so screen Y must follow icon Y directly; the launcher transform likely negates Y | High | Icons | c734, c735 |
| Launching ps2link from the launcher on the console fails since one of the 2026-12-13 merges (owner suspects a video mode conflict). Suspects: launch-time cache flush (folder-rename merge), GS state from the vignette alpha test. Not investigated | High | Launch | console report 2026-12-13 |
| Folder rename: the rename watch is a single slot; a second rename queued while the first runs overwrites it, so the first folder keeps a stale pin and the second loses its pins before its rename ends (reproduced in PCSX2). Fix: one watch per queued job (`src/Ui/FilesScreen.cpp` WatchRename/FinishRename) | Medium | Files | verifier of ps2-264-folder-rename |
| Cache: a failed cache write still marks the cache clean (`savedSignature` set before `BeginAppCacheWrite`, result never reported), so later checks in the session skip the write; the next boot corrects it (`src/Storage/AppDiscovery.cpp:364`) | Medium | Storage | same |
| Held-button gate arms once per boot only; a button held when the pad becomes ready again (re-plug, failed launch with Cross held) still gives a press (`src/Platform/Pad.cpp`, `PadMapping.h`) | Medium | Input | same |
| Folder rename lows: no up-front room check on cards (write fails safely after copying); both folders kept if removing the old one fails; pin match ignores case on case-sensitive cards; first press within 170 ms of pad ready is eaten; Rename offered for the launcher's own folder (config/cache paths then stale) | Low | Files | same |
| Text bottom rows: confirm on the console after 09817ce | Unknown | Text | c727, c730 |
| Packed ELF hangs on the console | High | ps2pack stub | c731 |
| Card-owner low V6: a card FAT scan over 12 s on a real card (V2, V3 and V5 were fixed in storage-dates; V6 state not recorded) | Low | Monitor | c696, c698, c699 |
| Pause during the late-size hold: one tick of card work can still run; card listings fail between the 12 s give-up and the late reply | Low | Worker | c699 |
| Menu ink finding (the commit was reverted; finding stays open) | Low | Options menu | c699 |
| Apps menu: a catalogue change while the menu is open (card pulled) leaves stale rows | Low | Apps | c700 |
| Pin lines beyond the 16th become pins when a slot frees | Accepted | Config | c621 |
| Queued file operation: a launch pause between the queue check and the first plan step still stops and drops the job | Low | FileOps | c644 |
| Not exercised anywhere: USB hot plug, BIOS versions other than SCPH-79001, broker recovery, card folder with more than 64 sub-folders, launch during a long removal on a card | Test gap | Storage | c644, c672, c699 |

## Open questions to the owner

| Question | Context | Source |
|---|---|---|
| Should the default video mode follow the console region (576i on PAL consoles)? 480i is a 60 Hz signal on PAL. | Default is 480i now | c709 |
| Should a pending (not yet applied) Video row value have a visual cue? The boards define none. | | c722 |
| Benchmark consoles and a comparison against wLE: which fat and slim models, and is a boot-time comparison against wLE required? | Plan question 17; owner: "not known yet; test at the end" | c665, plan |
| Hex viewer paging: the hex viewer still pages with L2/R2 (Up/Down move one row). Keep or change? | Left pending confirmation after "L2/R2 don't make sense" | c669 |
| Section-change motion: judge the proposed cover on screen | Proposal built in dda2d0c | c686, c688 |
| Icon animation Off freezes the icon at frame 0; is that the wanted frame? | Fixed to frame 0 in review-leftovers | c695, c699 |
| Remaining Settings rows: Picture detail, Safe margin, Controller group, App library group: values, or drop from the prototype? | Not built | c695, c701 |
| Launching an app writes launcher.cache into that app's folder on the device it was launched from. Intended? | Observation | c700 |
| Licence: MIT is "probably"; no licence file yet | Plan question 15 | c665 |
| Project name: techlauncher until a better one | Plan question 16 | c665 |

## Remaining plan items

| Item | State | Source |
|---|---|---|
| MX4SIO and MMCE as native devices (SIO2 exclusion in the inventory; mmceman/mmcedrv, mx4sio_bd) | MMCE SD card browse is on `ps2-264-disc-mmce` (rail rows MMCE 1 and MMCE 2). Open: an app on the SD card does not start, because the IOP reset before a launch removes `mmce0:`; pad and Apps lag while an MMCE is scanned. MX4SIO not built (D72). | c657, c713 |
| HDD (ATA FAT/exFAT, APA/PFS) and hard disk manager | After the prototype; no console to test | c657, c662 |
| NTFS | Later, as a full read/write driver; not in the prototype | c659 |
| Network | Out for now | c657, c663 |
| Remaining Settings rows (Picture detail, Safe margin, Controller, App library) | Not built; see questions | c701 |
| Flicker filter for 480i | Not built; suspect for the remaining text artefacts | c730 |
| Hex viewer paging | Pending the owner's answer | c669 |
| PS5 keyboard mapping check | Mapping is from memory, not checked against a PS5 | c671 |
| Licence file | MIT provisional; no file in the repo | c665, c666 |
| IOP-side discovery in the monitor | Queued | c725 |
| Real icon correctness, plain rotation and upright orientation for real icons | In progress (icondiag) | c730, c733, c734 |
| Home scene gradients for the 16-bit frame | Rework or remove; not started | c728 |
| Text editor (opened from the Files menu) | After the prototype | c662, c670 |
| Launch keys (held at boot, LAUNCHELF.CNF import) | On hold | c667 |
| Start disc | Built on `ps2-264-disc-mmce`: Home disc entry with the title ID, Files `SYSTEM.CNF`. PS2 and PS1 starts pass on the console (2026-12-14). DVD video does not start (D70). | D68, D76 to D78 |
| MechaCon version and model rows in About this console | Not built: no verified safe call | c652 |
| Sidecar IRX bundle | After the prototype | c663 |
| VU1 geometry and partial redraw | Not built; VU1 cube program was dropped (EE clipping) | c645, c648 |
| Edge anti-aliasing (AA1) | Off; needs a console test | c613 |
| Memory card update release: a build that installs as the system update on a memory card and starts at power on. Needs the drive init of the console menu (see open findings). | Wanted, not started | 2026-12-14 |
| Own ELF loader with arguments and an option to keep the IOP state | Open | c599 |
| Error screen for a failed launch | Not designed | c599 |
