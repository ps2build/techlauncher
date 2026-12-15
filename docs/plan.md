# techlauncher product plan

This file is the product plan for techlauncher, the PS2 launcher and file manager that replaces uLE, wLE and LaunchStation. It has three parts:

| Part | Content |
| --- | --- |
| [Decisions](#decisions) | Every settled decision, with date and source. Later decisions override the plan text. |
| [Open questions](#open-questions) | The plan's 27 numbered questions with their status, then the open items that have no number. |
| [Plan text](#plan-text) | The plan document as exported, with names replaced and with "Changed" notes where a later decision overrides the text. |

Sources:

| Source | What it is |
| --- | --- |
| Plan document | Online document of techwritescode (id `S32L82a5tFpyLzYB6554LD`), revision 60, exported 2026-12-13. The online copy is not needed: the full text is in [Plan text](#plan-text) below. |
| Running log | Windshift ticket PS2-264 (workspace PS2BUILD), comments #589 to #735 (2026-12-12 to 2026-12-13). "#NNN" below is a comment id on that ticket. Ids #684 and #685 are not in the comment list; their content is unknown. |
| Design boards | `docs/design/`. The boards are the UI spec; only techwritescode's explicit changes override them (#597). `ToolsB.dc.html` is superseded by D24. `Home.dc.html` and `Motion.dc.html` disagree on timings and strip hints; `Motion.dc.html` was followed (#609), and navigation timings are now halved (D31). |
| Code | Facts marked "code" were read from this branch (`ps2-264-handoff-docs`, based on main `950808d`). |

When a decision here and the plan text disagree, the decision wins. When a decision and a design board disagree, the decision wins only if it is marked as techwritescode's change.

## Plan status

| Item | State | Source |
| --- | --- | --- |
| Plan approved, build started | Yes, 2026-12-12 ("let's build this plan out then") | #589, ticket description |
| Milestone | PS2-264 "Launcher milestone 1: memory card and USB" | ticket |
| Current target | The prototype: memory card and USB first, other devices one at a time, no overcommit | #589, #662 |
| Repository | `github.com/ps2build/techlauncher`, private, branch `main` | #666, #720 |
| Plan document edits | The plan document was last updated at revision 60. Decisions after that (most of 2026-12-13) exist only in PS2-264 and in this file. | plan doc, #651, #663 |

## Decisions

Dates are when techwritescode said it. "Agent" in the source column means the choice was made during implementation and accepted by techwritescode through a merge or a later instruction, not stated by them directly.

### Scope and process

| # | Decision | Date | Source |
| --- | --- | --- | --- |
| D1 | Build the plan. Memory card and USB first; other devices are added one at a time afterwards. Do not overcommit on the first draft. Clean, modular codebase. | 2026-12-12 | #589, ticket |
| D2 | C++20 with the LLVM toolchain, `-fno-exceptions -fno-rtti`. Smart pointers (`std::unique_ptr`) for ownership. | 2026-12-12 | #589, ticket |
| D3 | No C++20 modules: ps2build v1.0.0 rejects `.cppm` sources and the LLVM toolchain ships no `clang-scan-deps` (tracked as PS2-265). One header and one source per concept, in layer folders. | 2026-12-12 | ticket |
| D4 | The design boards and this plan are the spec. Build what they show; leave out and report what cannot be built; never substitute or invent UI. Only techwritescode's explicit changes override a board. | 2026-12-12 | #597 |
| D5 | Screens carry no explanatory sentences. The bottom strip does not repeat the L1/R1 hints of the top bar. | 2026-12-12 | #589 |
| D6 | UI drawing primitives are reusable and orderly: screens compose shared primitives (`src/Ui/Widgets`); a new shape becomes a primitive. | 2026-12-12 | #592, #602 |
| D7 | Devices in scope: memory cards, USB, MX4SIO, MMCE; HDD is built without a hardware test (no console with an HDD available). | 2026-12-12 | #657 |
| D8 | Prototype scope cut: HDD and the hard disk manager, the text editor and runtime polish wait until after the prototype. Video modes were in this cut and were brought back (D41). | 2026-12-12 | #662, #682 |
| D9 | Network is out for now (settles question 3 as "none for the time being"). | 2026-12-12 | #657, #663 |
| D10 | Block devices use FAT32 and exFAT through the SDK driver (`bdmfs_fatfs`). NTFS is out of the prototype; later it needs a full read and write driver. | 2026-12-12 | #657, #658, #659 |
| D11 | Review once per two batches; before the prototype only serious findings are fixed. | 2026-12-12 | #662 |
| D12 | A permanent debug-only scripted pad input, read from `host:input.script`, for screen checks. Switch `INPUT_SCRIPT_ENABLED` in `src/Platform/InputScript.h`. | 2026-12-12 | #662, #672 |
| D13 | Parallel emulator instances are allowed; each must have its own memory card files (the files are locked by the instance using them). | 2026-12-12 | #662, #664 |
| D14 | Code lives in git, private repo `ps2build/techlauncher`. | 2026-12-12 | #662, #666 |
| D15 | `main` is pushed after each merge whose branch passed an independent check. In-progress branches stay local. Standing approval; covers this repo's `main` only. | 2026-12-13 | #720, #721 |
| D16 | Other launchers are reference only (Reference policy below). For ELF launch, wLE and the SDK loaders were studied for edge cases as facts; no code or structure copied. LaunchStation was not studied (no source found). | 2026-12-12 | #595, #599 |

### Navigation and screens

| # | Decision | Date | Source |
| --- | --- | --- | --- |
| D17 | Pane navigation: Left/Right move focus between panes, Up/Down move inside the focused pane. In the rail, Right or Cross enters the main pane; in the list, Left returns to the rail. L2/R2 are unassigned. | 2026-12-12 | #593, #594 |
| D18 | The same Up/Down rule on every page; L2/R2 removed from side lists (Tools list at the time). | 2026-12-12 | #669 |
| D19 | Top bar sections sit in fixed-width slots, so the L1/R1 badges do not shift. | 2026-12-12 | #594 |
| D20 | A name that does not fit scrolls (marquee) when its item is current in the focused pane: 1 s hold, 1 px per field, loops with a gap. Other names are cut with "...". | 2026-12-12 | #596 |
| D21 | Apps has no device rail. The grid takes the full width; the device filter is a "Devices" value row in the Apps Options menu (Triangle): All, then each ready device; the value shows in the Apps header. | 2026-12-12 | #655, #656 |
| D22 | The Files rail lists devices only, with no "All devices" row. The first ready device opens on first entry; Circle at a device root does nothing. | 2026-12-12 | #655, #656 |
| D23 | In the Files rail, Up/Down skip devices that are not ready. | 2026-12-12 | #676 |
| D24 | The Tools section is removed. Sections are Home, Apps, Files, Settings. Console info and Power off move to Settings; the hex viewer (and the text editor, when built) open from the Files Options menu ("View as hex"). Hard disk manager and Start disc have no place until they are built. | 2026-12-12 | #670, #674 |
| D25 | Settings group "Console info" is named "About this console". | 2026-12-13 | #704 |
| D26 | The Options menu shows only working items. For an app that is pinned, it shows "Unpin from Home" in place of "Pin to Home". | 2026-12-12 | #611, #612 |
| D27 | On-screen keyboard follows the PS5 keyboard: Square delete, Triangle space, L1/R1 cursor, L2 shift, L3 symbols page, R2 or Start done, Circle cancel. The mapping is from memory, not checked against a PS5. | 2026-12-12 | #671 |
| D28 | Files sort: a Sort row first in the Files Options menu, cycling Name, Changed, Size, Title. Folders first; Changed sorts newest first; Size largest first. One global setting, `sort=`. No display modes. | 2026-12-13 | #701, #704 |
| D29 | Folders are renamable on memory cards and USB. A pin that points inside a renamed folder is dropped. | 2026-12-13 | #717 |
| D30 | A held pin's icon keeps its own turning angle while it is moved. | 2026-12-13 | #719 |
| D31 | Navigation motion is twice as fast as the boards (for example row move 0.36 to 0.18 s). Veil, notices, progress fill and repeating cycles unchanged. Confirmed on the console ("The speed feels good now"). Values in `src/Motion/Tokens.h`. | 2026-12-13 | #712, #716 |
| D32 | Launch keys are on hold: no import from LAUNCHELF.CNF (question 8) and no held-at-boot launch key on Home pins for now. | 2026-12-12 | #667 |
| D33 | The placeholder cube's colour is one of the board's app colours, picked by an FNV-1a hash of the lower-cased path without the device root. | 2026-12-12 | #598 |

### Settings and video

| # | Decision | Date | Source |
| --- | --- | --- | --- |
| D34 | Video modes: 1080i (960x540 buffer), 720p (640x720), 480p (720x480), 480i (640x448), 576i (640x512). One scaling point in the draw list. Selection by Settings row, by held button at boot and by launch argument. | 2026-12-13 | #687, code `src/Gs/VideoMode.h` |
| D35 | Default video mode is 480i. This replaces the plan's 1080i and the interim 720p (#687). With no `video=` line the launcher starts in 480i. | 2026-12-13 | #709, #722 |
| D36 | Video row: Left/Right change only the shown value; Cross applies ("Apply" hint, as on the board); then the keep/revert dialog. Leaving the row discards the pending value. Cross with nothing pending stores the active mode if it differs from the stored one, with no dialog. | 2026-12-13 | #709, #722 |
| D37 | A mode is stored only on Keep. Revert restores the mode that was on screen. Keep/revert times out after 15 s. | 2026-12-13 | #687, #690 |
| D38 | A button held at boot picks the mode for that boot only. Triangle gives 480i (was 480p; 480p is invisible on composite). Square gives 576i on a PAL console and 480i otherwise. | 2026-12-13 | #709, #690, code `src/Gs/VideoSelect.h` |
| D39 | Picture position row: Left/Right step the active axis, Cross switches axis, hint "Axis". One output pixel per step horizontally; equal steps vertically in every mode; per-mode limits. Stored once on leaving the row as `position=x,y`. | 2026-12-13 | #701, #703, #704 |
| D40 | Display > Icon animation (On/Off), stored as `iconanimation=`. Off also stops the turning; Off shows frame 0. | 2026-12-13 | #695, #699, #704 |
| D41 | Video mode selection is needed now, not after the prototype, because nothing could be tested on the console without it. Agent decision following techwritescode's "you should be able to pick video mode". | 2026-12-12 | #663, #682 |

### Rendering

| # | Decision | Date | Source |
| --- | --- | --- | --- |
| D42 | VU0, VU1 and the GS are free to use fully ("we have the whole of VUX and GS to ourselves"). VU1 microprograms may be written in VCL. | 2026-12-12 | #605, #627 |
| D43 | Frame buffers stay 16-bit. Static chrome (ground, metal bands, brush) is computed once at full precision with a proper dither (64x64 blue noise) and drawn as textures. The 32-bit buffer experiment is dropped. VRAM stays free for .icn icons. | 2026-12-12 | #607, #608, #613 |
| D44 | Save icons (.icn) must be rendered, so VRAM keeps room for their 128x128 16-bit textures. | 2026-12-12 | #607 |
| D45 | Glass cubes: sharp flat-faced cubes; for each viewer-facing face the other faces are displaced by apparent depth (index 1.5) and clipped to that face's outline on the EE; one flat tone per panel; contributions weighted by facing angle so corners do not flicker. Drawn on the EE, not VU1. Constants in `src/Ui/GlassLook.h`. Merged on techwritescode's "Merge now". | 2026-12-12 | #639 to #648 |
| D46 | Home reflection: the cube mirrored in the plane of its own base, same camera, so its vertical edges continue below it. No shadows. | 2026-12-12 | #630 |
| D47 | Home floor shade ends halfway between the horizon and the bottom of the frame and fades over its last 70 px (`FLOOR_END_Y`, `FLOOR_FADE_Y` in `src/Ui/HomeScene.cpp`). "Half the screen" is the agent's reading. | 2026-12-12 | #630 |
| D48 | Cube tilt 8 degrees (was 18), applies to Home and Apps cubes. | 2026-12-12 | #631 |
| D49 | Cubes sit on the floor; the focused pin lifts 6 px, the others 0 (`LIFTS` in `src/Ui/PinCarousel.cpp`). | 2026-12-12 | #634 |
| D50 | Background pattern removed for now (stripes and scanlines): it looked bad on the console. Plain backdrop. | 2026-12-13 | #709, #722 |
| D51 | The vignette stays but must be drawn smooth (it showed as patchy, tiled cells). Preferred fix: one small baked, dithered falloff texture drawn full-screen with bilinear filtering. The removal branch was set aside. | 2026-12-13 | #727, #729 |
| D52 | Real save icons (icon.sys/.icn) are drawn with plain rotation only, no custom view matrix. Custom framing stays only for the placeholder cube if needed. They must show upright: on the console they showed upside down (#734, #735), and screen Y follows icon Y directly (icon Y is negative upward). | 2026-12-13 | #733, #734, #735 |
| D53 | Fonts stay at 4 bits per pixel. IBM Plex Sans is the UI font ("the current font is good"). | 2026-12-12 | #665, #679, #680 |

### Storage, config and launch

| # | Decision | Date | Source |
| --- | --- | --- | --- |
| D54 | Config file is `launcher.cfg` in the folder of the launcher ELF exactly as `argv[0]` gives it, on any device prefix. `key=value` lines; one `pin=<path>` line per pin in Home order. Unknown lines and CR LF are kept. Pins stay in memory only if `argv[0]` has no folder or the write fails. | 2026-12-12 | #611, #615, #617 |
| D55 | Config keys in use (code): `colours=`, `motion=`, `confirm=`, `video=`, `iconanimation=`, `sort=`, `position=`, `pin=`. | 2026-12-13 | code `src/Storage/SettingsText.cpp`, `ConfigText.cpp` |
| D56 | The discovery cache `launcher.cache` is written before a launch only when its contents changed since the last write; never unconditionally. | 2026-12-13 | #718 |
| D57 | The host: device appears only when `argv[0]` starts with `host:` (no probe, because an open on the ps2link host driver can wait without end). | 2026-12-12 | #653, #660 |
| D58 | The IOP monitor is the only caller of the memory card manager while idle; it reads free space itself. The EE does not link libmc and `rom0:MCSERV` is not loaded. | 2026-12-13 | #692, #693, #696 |
| D59 | USB free space without iomanX: the monitor wraps the ROM ioman `AddDrv` export, records the `mass` device and calls its devctl for free and total size. Keep IOP code minimal ("Can we take what we need out of iomanX and use it directly?"). | 2026-12-13 | #705, #723 |
| D60 | App discovery should move to the IOP ("so we aren't blocking EE and SIF"): walk folders and read icon.sys and title.cfg on the IOP, ship packed batches; .icn models stay EE-side, fetched lazily. Matches question 27. Not built yet. | 2026-12-13 | #725 |
| D61 | ELF launch for the first draft: the SDK `elf-loader2` loads and jumps; an own ELF check runs first (header, every load segment inside the file and inside 0x100000 to 32 MB, entry inside a segment); `argv[0]` is the full path; everything is restored if the loader returns. | 2026-12-12 | #599 |

### Build and size

| # | Decision | Date | Source |
| --- | --- | --- | --- |
| D62 | `pack: true` on the launcher target; release build (stripped, `-O2`, `--gc-sections`). `-O2` kept over `-Os` (7% smaller packed) because frame smoothness is a requirement. | 2026-12-12 | #676, #677 |
| D63 | The draw list is allocated at start; `__cxa_demangle` is defined locally so the libc++abi demangler is not linked (`src/Platform/Demangle.cpp`). | 2026-12-12 | #678 |
| D64 | Packed ELF working cap is about 330 KB (question 9). No further size work unless it grows well past that. Packed size at main `950808d`: 355,744 bytes. The packed ELF hangs on the real console when started through ps2link (unresolved, #731, #733); the unpacked ELF is used on hardware. | 2026-12-12 | #680, #732 |
| D65 | LTO is not used: lld rejects mixing the embedded IRX objects and libc++/libunwind objects with LTO objects. Needs ps2build/toolchain support. | 2026-12-12 | #678 |
| D66 | MMCE support starts with the SD card files through `mmce0:`/`mmce1:` (browse, copy, apps). Card and channel switching and game ID switching come later. | 2026-12-13 | disc-mmce-plan.md Q1 |
| D67 | An MMCE SD card is its own rail row; the emulated card stays "Memory card N". | 2026-12-13 | disc-mmce-plan.md Q2 |
| D68 | Start disc is a Home pin while a disc is in the tray, and a row in Files on the disc device. | 2026-12-13 | disc-mmce-plan.md Q3 |
| D69 | PS1 discs start through `rom0:PS1DRV`. | 2026-12-13 | disc-mmce-plan.md Q4 |
| D70 | DVD video discs show as "DVD video" and do not start. | 2026-12-13 | disc-mmce-plan.md Q5 |
| D71 | App discovery does not walk a disc; the disc is one app. | 2026-12-13 | disc-mmce-plan.md Q6 |
| D72 | MX4SIO waits until after MMCE; the SIO2 module set is chosen so that it fits later. | 2026-12-13 | disc-mmce-plan.md Q7 |
| D73 | If a disc is inserted while Home shows, the disc becomes the first Home icon and the carousel turns to it. | 2026-12-13 | Owner request |
| D74 | iomanX loads before the USB and MMCE modules. All devices are read in the ROM ioman layout, which iomanX gives for its own devices. | 2026-12-13 | disc-mmce-plan.md risk 1 |
| D76 | Home names a disc by its title ID from `SYSTEM.CNF` (for example `SLUS-20062`). The disc has no game name. A name from a title list or from a memory card save is not planned. | 2026-12-14 | Owner request |
| D77 | The monitor acts on a disc type only after 4 polls in a row give the same type (about 1 s), so a disc does not show and go away during spin-up. | 2026-12-14 | Console report |
| D78 | A disc start resets the IOP to the ROM modules and waits for the drive before `LoadExecPS2`. PS2 and PS1 starts pass on the console. | 2026-12-14 | Console report |
| D75 | Settings has a debug mode. It turns on the log file on a memory card, which a small ELF run through ps2link reads. Deferred: the first version is on branch `ps2-264-log-file` (4f01e43) and the reader is `scratch/logpull`. | 2026-12-14 | Owner request |

## Open questions

### Numbered questions from the plan

| Q | Question (short) | Status | Answer | Source |
| --- | --- | --- | --- | --- |
| 1 | Which project is "LaunchStation-r3z" | Decided | It is private, so it is not a source to study. | #665 |
| 2 | Game loading | Decided | None. | #663 |
| 3 | Network in v1 | Decided for now | None for the time being. | #657, #663 |
| 4 | Save-format converter and card-image editor | Decided | Later, as a separate tool. | #663 |
| 5 | Exploit installer and KELF binder | Decided | Dropped. | #663 |
| 6 | Secondary IRX packaging | Decided for now | All embedded; a sidecar bundle can come after the prototype. | #663 |
| 7 | IOP reset at boot | Decided | Always one reset. | #663 |
| 8 | Import launch keys from LAUNCHELF.CNF | On hold | Launch keys are not needed for now. | #667 |
| 9 | Packed boot-ELF cap | Decided for now | About 330 KB packed (not 128/192/256 KiB). | #676, #680 |
| 10 | 1080i layout | Decided, then superseded | 960x540 16-bit double-buffered for 1080i; the default mode is now 480i and each mode has its own buffer size (D34, D35). | #663, #687, #709 |
| 11 | UI font | Decided | IBM Plex Sans, the current font. | #665 |
| 12 | 240p/288p in v1 | Decided | No. | #663 |
| 13 | IOP monitor module language | Decided | C. | #651 |
| 14 | PSX DESR support | Decided | Later. | #663 |
| 15 | Licence | Open | "MIT, probably". No licence file in the repo yet. | #665, #666 |
| 16 | Project and ELF name | Partly decided | "techlauncher until there is a better one". | #665 |
| 17 | Benchmark consoles | Open | Not known yet; test at the end. | #665 |
| 18 | Languages in v1 | Decided | English only. | #663 |
| 19 | Walk caps | Decided | Depth 8, 4,096 ELFs per volume. | #651 |
| 20 | Titles from OPL title.cfg and `<ELF>.cfg` | Decided | Yes, read after icon.sys. | #663 |
| 21 | Icons in v1 | Decided | Lit and animated like the system browser. | #651 |
| 22 | What "meets the PSU standard" means | Decided | A folder as a PSU unpacks it, with icon.sys and its icons; apps without one keep the glass cube. | #651 |
| 23 | Full background walk | Decided | Every boot. | #651 |
| 24 | POPS per-game ELFs | Decided | Skipped. | #663 |
| 25 | HDD partitions walked | Open | Not answered; HDD is after the prototype. | #663 |
| 26 | Cache location | Decided | One file on the boot device. | #651 |
| 27 | Walk implementation | Decided | IOP walker (c) first; raw FAT/exFAT parsing (b) only if (c) fails the gate. Reaffirmed 2026-12-13 (D60). | plan doc, #725 |

### Open items without a number

| # | Item | State | Source |
| --- | --- | --- | --- |
| O1 | Section-change motion | Not designed in the plan. A "section-change cover" was built as a proposal; techwritescode has not judged it on screen. | plan doc, #686, #688 |
| O2 | Default mode on PAL consoles | 480i is a 60 Hz signal; a region-based default (576i on PAL) may be safer. Not decided. | #709 |
| O3 | 16-bit gradients and dither on hardware | Stripes and scanlines removed (D50), vignette to be smoothed (D51). Home light shafts and floor glow show green/blue moire bands on the console; to be reworked or removed for 16-bit. | #726, #728 |
| O4 | Hex viewer pages with L2/R2 | Left as is pending confirmation; Up/Down move one row. | #669 |
| O5 | Settings rows not built | Picture detail, Safe margin, the Controller group and the App library group: no answer on what they hold or whether they are dropped from the prototype. | #695, #701 |
| O6 | Non-ASCII file names | Show as their 8.3 alias (driver level; the SDK is frozen). Needs a decision. | #700 |
| O7 | Apps grid columns | 7 narrower columns chosen by the implementing agent after the rail was removed; techwritescode's confirmation is not recorded. | #656 |
| O8 | Failed launch | The error screen for a failed launch is not designed. An own loader with arguments and an option to keep the IOP state are open. | #599 |
| O9 | Cache file location in practice | Observed in the emulator: launching an app wrote `launcher.cache` into that app's folder on the device it was launched from, while question 26 says one file on the boot device. D56 settles when it is written, not where. Not re-checked. | #700, #718 |
| O10 | Text editor, hard disk manager | After the prototype (D8). No place in the UI until built (D24). Start disc is built: Home disc entry and Files `SYSTEM.CNF` (D68). | #662, #670 |
| O11 | Glass cube for apps with no icon.sys versus a glass case for every model | Plan left it undecided; question 22's answer keeps the glass cube for apps without icon.sys. Whether real icons sit in a glass case is not stated. | plan doc, #651 |

## Plan text

The rest of this file is the plan document (revision 60) as exported. Names are replaced with techwritescode. Notes that start with **Changed** record later decisions; the decision tables above are the reference.

The plan is a C++ launcher and file manager for every PS2 storage device. It draws an interactive 1080i frame before loading any driver it does not boot from, and an IOP monitor module keeps device stalls away from the UI. This is a plan only; nothing is built until it is approved. **Changed:** approved on 2026-12-12 and the build started the same day (#589).

- **Starting point:** the four names are three codebases. uLE and wLE are one AFL-2.0 tree. LaunchStation (2 MB ELF, ended on 2026-12-11) and wLE R3Z (no license file) are its descendants. None of their code is reused; parity comes from behaviour.
- **Where they lose time:** each resets the IOP and loads 7 to 9 modules before its UI. wLE blocks on USB plus a busy-wait before pad init, and LaunchStation reads a 2 MB image off the boot device.
- **Decisions that shape everything else:**
  - Scope: game loading and the save suite (questions 2 and 4).
  - Network set in v1 (question 3).
  - IRX packaging and the boot-ELF size cap (questions 6 and 9).
- **Next step after approval:** set up the build PC with ps2build, then build the IOP monitor and the frame thread first. They carry the two hardest requirements: no freezes and the fastest first frame.

### Fixed requirements

These come from techwritescode (2026-12-12) and are constraints, not options. Every section below is written to fit them.

1. **Language:** C++, built with ps2build. The runtime subset is set in the C++ subset and runtime section.
2. **Config:** the defaults are compiled in. An optional config file beside the ELF is an escape hatch, not a requirement. No other config locations are searched (no mcN:/SYS-CONF/ walk).
3. **Display:** 1080i by default, with the resolution selectable in Settings. **Changed:** the default is 480i (D35).
4. **Storage inventory:** a first-class subsystem. The UI never freezes or drops frames because a device is unstable, slow to enumerate or slow to spin up. This covers slow USB, MX4SIO, MMCE, HDD and network.
5. **Concurrency:** use as much as possible to stay light. The EE is one core, so EE work is concurrent through scheduling: priority threads with explicit yield points. That runs alongside the IOP, whose drivers and asynchronous RPC give the real parallelism.
6. **Toolchain:** ps2build. A build PC is provided once this plan is approved.
7. **PS2 only:** portability is not a factor. Code is written for the EE, GS and IOP directly, with every hardware optimization that pays off. No abstraction layers are kept for their own sake.
8. **App library:** every ELF on every volume is found automatically, as in LaunchStation but not limited to its folders, with a per-volume cache keyed by volume identity. Apps that meet the ps2build PSU standard show their 3D icons, as the system browser does. Set in the App library and icons section.
9. **Reference only:** wLE, LaunchStation and the other launchers studied show what is possible and which workarounds exist. No code or structure comes from them. Set in the Reference policy section.

> **Changed** (2026-12-13, #709): the default is 480i. 1080i, 720p, 480p and 576i are selectable in Settings (D34, D35). Requirement 6: the build runs on the owner's PC with ps2build (#589).

### Source inventory

The four names cover three codebases, and none can be reused as code. uLE and wLE are one AFL-2.0 codebase. LaunchStation's grant covers only its author's own code and ends on 2026-12-11. wLE R3Z has no license file.

| Project | Upstream | Latest release | Last commit | State | License | Reuse in an original implementation |
| --- | --- | --- | --- | --- | --- | --- |
| [uLaunchELF (uLE)](https://github.com/ps2homebrew/wLaunchELF/releases) | Same repo as wLE (`AKuHAK/uLaunchELF` and `ps2dev/uLaunchELF` redirect there) | Tag 190107 (sp193, 2019-01-07); classic line v4.42d (2013) | n/a (history continues as wLE) | Superseded by wLE | AFL-2.0 | Ideas only. Copied code carries the AFL attribution duty. |
| [wLaunchELF (wLE)](https://github.com/ps2homebrew/wLaunchELF) | ps2homebrew/wLaunchELF | Rolling `latest` pre-release, source 2026-10-13 | 2026-10-12 (docs). Last code burst was May to June 2026 (uyjulian). | Sporadic. 40 open issues, FTP regression #148 (Jul 2026) unanswered. | AFL-2.0. `chkesr.c` is under the Free McBoot License, not AFL. | Ideas only. Never copy `chkesr.c`. The 8x16 font is in-repo AFL; ELISA100.FNT is external. |
| [wLaunchELF\_ISR](https://github.com/israpps/wLaunchELF_ISR) (base of R3Z) | israpps/wLaunchELF\_ISR | `latest`, 2026-01-14 | 2026-01-14 | Sporadic | No LICENSE file; AFL by derivation | Do not copy. |
| [LaunchStation](https://github.com/Diegoprofeta/Launchstation) | NathanNeurotic/Launchstation, now private or deleted. Public mirror: Diegoprofeta/Launchstation, HEAD ba3a6aa (2026-12-08). | Rolling build 1305 ([PSX-Place](https://www.psx-place.com/resources/aio-launchstation.1819/), 2026-12-02). Build 1290 was the newest one inspected. | 2026-12-08 | Ended about 2026-12-10/11. The author asked anyone who wants it to continue it ([thread](https://www.psx-place.com/threads/aio-launchstation-official.51487/)). | 0BSD for NathanNeurotic's own code only. Inherited code, fonts, themes, media and binaries are excluded ("License: MULTI"). | Do not copy without a per-file audit. Fonts and themes are excluded from the grant. |
| [wLaunchELF\_R3Z](https://github.com/saildot4k/wLaunchELF_R3Z) ("r3z", reading A) | saildot4k (R3Z3N), fork of wLE ISR | v4.80\_R3Z, rolling `latest` | 2026-10-17 | Quiet since mid-October. The author wants it renamed and moved to ps2homebrew. | No LICENSE file | Do not copy. |
| saildot4k/Launchstation ("r3z", reading B) | R3Z3N's fork of LaunchStation | Rolling 2026-10-28 (ceaa178) | Unknown | Repo unreachable on 2026-12-12 | Unknown | Do not copy. Unverified. |

Lineage: LaunchELF → uLE (EP, dlanor) → wLE (SP193, AKuHAK, uyjulian) → wLE ISR → wLE R3Z → LaunchStation → saildot4k/Launchstation. Feature parity therefore comes from behaviour and docs, written fresh. LaunchStation already builds with ps2build (`ps2.yaml`, `pack: true`, `embed_irx`, LLVM for both EE and IOP). That makes it useful as a reference for how a large launcher sits on ps2build.

"LaunchStation-r3z" has two readings. This plan treats wLaunchELF\_R3Z as the r3z column, because its source is readable and both forks build on it. Open question 1 asks which one you meant.

### Feature matrix

The four differ mainly in device coverage, network and extras; the core filer is common. Sources are listed per column below the table. \[inferred\] marks claims not read in a source. The uLE column is the 190107 tag; where it differs from wLE only by predating BDM, that is inferred from the lineage.

| Feature | uLE (190107) | wLE (`latest`, 2026-10) | LaunchStation (build 1290) | wLE R3Z (v4.80) |
| --- | --- | --- | --- | --- |
| Filer ops | Copy, cut, paste, delete, rename, mkdir, multi-select | Same, plus mcPaste and psuPaste. MAX\_ENTRY is 2048. | Same, plus safe replace (.lsnew then read-back), zip, paste-as and PathPad bookmarks | wLE set |
| Sorting and display | Name, title, mtime \[inferred\] | None, name, title or mtime; 3 display modes | 7 sort keys, 4 display modes | wLE set |
| mc0/mc1 | Yes | Yes (homebrew mcman-old) | Yes, plus multitap mc2 to mc7 | Yes |
| USB mass | usbhdfsd FAT32 \[inferred\] | BDM FAT/exFAT, multiple drives and partitions | BDM FAT/exFAT, vendored pre-rewrite usbd | BDM FAT/exFAT, multi-USB |
| MX4SIO | No | No (ISR builds only) | Yes; switching with MMCE needs an IOP reset | Yes; exclusive with MMCE |
| MMCE | No | No | Yes | Yes |
| i.LINK | No | No | Yes (iLinkman, IEEE1394\_bd\_mini) | No |
| HDD APA/PFS | Yes | Yes, plus HDD Manager | Yes, plus APA-Jail and PSBBN tools | Yes |
| ATA exFAT (BDM) | No | No | Yes | Yes |
| SMB | No | Compile-time only, off in releases | SMB1/2/3 client, plus an SMB server for cards | No |
| host: / UDPFS / NFS | host: | host: | host:, UDPFS and NFSv4.0 | UDPFS only (host: removed) |
| CDVD | cdfs | cdfs plus AllowDVDV | cdfs | cdfs |
| DESR xfrom0 / dvr\_hdd0 | No \[inferred\] | Yes | Yes | Yes |
| ELF launch with argv | ELF only, no user argv | ELF via elf-loader2; partition only, no user argv | argv from a file, the editor buffer or an `<elf>.arg` sidecar | Same as LaunchStation: up to 12 args, 255 chars each |
| Disc boot (SYSTEM.CNF) | PS2 and PS1 | PS2 and PS1; ESR via chkesr | Yes | Yes, plus Deckard patches |
| KELF | Via MISC/OSDSYS only | Via MISC/OSDSYS (moduleload) only | Direct | Direct |
| ISO / VCD / CUE launch | No | No | Neutrino, POPStarter, Ember | Neutrino, POPStarter, Ember |
| Config file | LAUNCHELF.CNF | LAUNCHELF.CNF, multi-page; boot dir, then SYS-CONF on mc | LAUNCHSTATION.CNF plus DASHAPPS, WLE-CLOUD and NEUT-ID files | LAUNCHELF.CNF; boot dir, then SYS-CONF |
| Launch keys | 12 keys plus auto timer | 12 keys plus Left/Right plus auto. Edge-triggered, no true held-at-boot. | Inherited, plus L3 held at boot | Inherited |
| Text editor | Yes | Up to 10 windows | Yes, plus a hex editor | Yes |
| FTP / network | PS2Net (FTP, netfs), static IP | PS2Net, static IP only. Regressed in the June 2026 build (#148). | FTP, PS2Link, SMB server, NTP, Google Drive backup, self-updater | Removed ("use UDPFS") |
| IRX strategy | Eager \[inferred\] | Eager USB and USB keyboard at boot; network, VMC and DVR on demand | Boot device only; the rest deferred | Boot device only; lazy per path |
| Theming | JPG skin, colours | JPG skin, colours, 8x16 font | 18 themes, PNG/JPEG wallpapers, fonts, animated backgrounds, BGM and SFX | Skins removed |
| Languages | .LNG | .LNG; ELISA100.FNT for Japanese titles | 9 built-in plus .LNG; KROM Japanese | 9 built-in; .LNG ASCII only |
| Misc tools | Debug info, poweroff, icon maker | HDD Manager, PSU, icon maker, JPG viewer, debug info, poweroff, VMC mount | Save converter for 13 formats, card-image editor, exploit installer, KELF binder, cloud backup | LoadBOOTer installer, KELF binder, APA header injection, timestamp fixes |
| Boot-path handling | argv\[0\] from mc, mass, cd, hdd | mc, mass, SwapMagic mass0:, cd, hdd0:PART:pfs:, host | Inherited; restart hands off to FMCB/OSDMenu | Inherited, plus the FMCB APA ELF fix |
| Packed ELF size | Not measured | 499,780 B LZMA; 1.62 MB image plus 1.76 MB BSS | 2,006,832 B (ps2build pack) | 456,788 B (ps2-packer) |

Sources: wLE [repo](https://github.com/ps2homebrew/wLaunchELF) (main.c, filer.c, config.c, draw.c, Makefile); LaunchStation [mirror](https://github.com/Diegoprofeta/Launchstation) (README, CHANGELOG, ps2.yaml, src/main\_boot.c); R3Z [repo](https://github.com/saildot4k/wLaunchELF_R3Z) (README, src/init.c, src/config.c) and [thread](https://psx-place.com/threads/wle-r3z-your-end-all-be-all-wle-with-support-for-all-devices.50381/).

#### Known bugs and complaints

- **wLE:**
  - PS2Net/FTP regressions: [#148](https://github.com/ps2homebrew/wLaunchELF/issues/148) and #123.
  - CNF not loaded from the launch dir or DVD (#68, #38); skin and lang not searched on both cards (#87).
  - Copy and paste failures: VMC (#104), HDD (#110), and an infinite folder self-paste (#32).
  - PS2PowerOff corrupting the HDD (#74).
  - Black screen on FHDB and modchip setups ([thread](https://psx-place.com/threads/wlaunchelf-black-screen.49813/post-421945)).
  - Requests: DHCP (#45), SMB2 (#44), TTF fonts (#40) and [1080i (#130)](https://github.com/ps2homebrew/wLaunchELF/issues/130).
- **wLE ISR / R3Z:**
  - MX4SIO freezes and pad loss (ISR #99, #103), and mc1 disappearing with MX4SIO.
  - Copy to hdd0 freezing at 126,464 KB (#109).
  - A Russian .LNG crashing 4.75, and a UDPFS FIN ACK timeout.
- **LaunchStation:**
  - An intermittent first `fileXioGetStat("usb0:/")` hang, with no proven root cause.
  - Only the first of two USB sticks listed (fixed later); the internal exFAT drive aliasing mass0: (#439).
  - i.LINK not found from build 1182; DESR dvr\_hdd0 freeze (#454).
  - Settings blocked during the library scan (#394).
  - 79 changelog entries marked "NOT TESTED" on hardware.

### Keep, drop or merge

The recommendation is a fast launcher and file manager: every storage device, no game loading, no save-format suite, no cloud. These are recommendations; each line is techwritescode's call. "Later" means not in v1, but the architecture leaves room for it.

| Feature | Pick | Reason |
| --- | --- | --- |
| Copy, move, rename, delete, mkdir, multi-select | Keep | Core job. |
| Safe replace on paste (write temp, verify, swap) | Merge in | LaunchStation's one clearly better filer behaviour; prevents half-written files. |
| Folder-into-itself and long-name guards | Keep | Fixes wLE #32 and #18 by design. |
| Sorting (name, mtime, size, title) and display modes | Keep | Cheap; title comes from icon.sys. |
| mc0/mc1 | Keep | Boot device for most users. |
| Multitap mc2 to mc7 | Later | Rare hardware; adds a module and test surface. |
| USB via BDM FAT/exFAT, multiple drives and partitions | Keep | Primary bulk storage. |
| MX4SIO, MMCE | Keep | Common in 2026 setups. Mutual exclusion on SIO2 is handled by the device inventory. |
| ATA exFAT (BDM) and APA/PFS HDD | Keep | Both HDD layouts are in active use (PSBBN, OPL). |
| HDD Manager: create, delete, rename, expand partitions | Keep | Needed to manage APA without a PC. |
| PSBBN install, APA-Jail, header injection | Drop | Belongs in PSBBN and OSDMenu tooling. |
| i.LINK | Later | Few users; the driver was unreliable in LaunchStation. |
| DESR xfrom0 / dvr\_hdd0 | Later | PSX-only; lazy modules make it cheap to add after v1. |
| cdfs, disc boot (PS2/PS1 SYSTEM.CNF) | Keep | Expected of a launcher. |
| ESR disc detection | Drop | wLE's code for it is under the FMCB license. Rewrite only if asked. |
| ELF launch with argv (`<elf>.arg` sidecar) | Keep | R3Z's model is simple and useful. |
| Direct KELF launch | Keep | Needed for System Update and OSDMenu setups. |
| ISO/VCD/CUE launch (Neutrino, POPStarter, Ember) | Drop | Game loading is OPL, NHDDL or Neutrino's job; it is the largest feature dependency. Open question 2. |
| host: (PS2Link) | Keep, lazy | Development workflow; the network stack loads only on use. |
| UDPFS | Keep, lazy | Fastest PC transfer; small stack (smap plus ministack). |
| SMB client | Later | Large stack (ps2ip plus smbman); the most-requested network feature. Open question 3. |
| FTP server, NFS, SMB server, NTP | Drop | FTP is wLE's most broken feature; UDPFS and host: cover transfers. |
| Cloud backup, self-updater, mbedTLS | Drop | The main reason LaunchStation's ELF is 2 MB. |
| Config file | Merge | Built-in defaults plus an optional new-format file beside the ELF. No LAUNCHELF.CNF reading. Open question 8. |
| Launch keys plus auto timer | Keep | Add true held-at-boot detection, read before any device init. |
| Text editor | Keep, minimal | Edits the config and .arg files; one buffer, no multi-window. |
| Hex viewer | Keep, read-only | Cheap, and useful on a format reverser's console. |
| Image viewer, BGM, SFX, user-supplied backgrounds | Drop | Boot cost and size with no launcher value. |
| Themes and skins | Merge | One original design with four built-in colour sets and its own moving Home scene; no skin images. |
| Languages | Keep | Built-in English; external UTF-8 string tables; Japanese through rom0:KROM. |
| PSU create and extract, VMC mount | Keep | Standard save movement. |
| Save-format converter suite, card-image editor | Later | A separate tool, or a v2 module loaded on demand. |
| Memory-card exploit installer, KELF binder (PS2KEYS.dat) | Drop | Security-sensitive and needs user keys; KELFBinder and OSDMenu already do it. |
| USB keyboard | Keep, lazy | Loads on first plug event, never at boot (wLE loads it every boot). |
| DS3/DS4 pads | Later | ISR-only today; adds USB modules. |
| Debug and console info | Keep | ROM version, model and MechaCon version for bug reports. |
| Power off | Keep | Spin down DEV9 and HDD properly first (wLE #74, #49). |
| Automatic discovery of every ELF (APPS/ and BOOT/ first, cached per volume) | Merge in | techwritescode's requirement, after LaunchStation. Bounded roots and a cache; scans never block the UI. |
| Lit, animated 3D icons for PSU-standard app folders | New | techwritescode's requirement. LaunchStation only shows a still, unlit save icon in a viewer. |

> **Changed** since this table: network (host: and UDPFS) is out for now, except that a host: device appears when the launcher itself is started from host: (D9, D57). HDD, the hard disk manager and the text editor wait until after the prototype (D8). MX4SIO, MMCE and HDD are in scope but not built yet (D7). Launch keys are on hold (D32). Debug/console info and power off live in Settings; the hex viewer opens from Files (D24). Rename covers folders too (D29). Block devices use FAT32 and exFAT; NTFS is later (D10).

### Reference policy

techwritescode (2026-12-12): wLE and LaunchStation can be used as references for what is possible and for workarounds, but their code quality must not spread into this codebase. The same rule covers every launcher studied here (uLE, ISR, R3Z, OSDMenu, PS2BBL, OPL). ps2sdk and ps2build are dependencies, not references.

- **No code crosses over:** nothing is copied, ported or translated from them, including small helpers, lookup tables and IRX sources. Their file layout, global state, naming and control flow are not models for ours. This also avoids their licenses: AFL-2.0 for wLE (with chkesr.c under the FMCB license), no license file for ISR and R3Z, and 0BSD for LaunchStation's own code only.
- **Workarounds become written facts:** anything learned from them goes into a workaround log in the repo. Each entry records the device or hardware behaviour, the symptom, why it happens if known, the source location where it was seen (repo, commit, file, line), and whether it reproduces on our hardware. Entries describe behaviour in prose; no code is pasted.
- **Read, then implement separately:** reading their source is its own research step that ends in log entries. Implementation works from the entry and our design, without their source open alongside.
- **Review gate:** a change that implements a workaround cites its log entry. Review checks it against our structure and rejects their patterns: fixed sleeps without a measured reason, EE-side polling loops, global mutable state, eager module loading. Where possible it also tests on hardware without the workaround, to confirm it is still needed.
- **Known patterns not to carry over:** an IOP reset plus 7 to 9 modules loaded before the first frame (all of them), a block on USB plus a busy-wait before pad init (wLE), and a 2 MB image read off the boot device (LaunchStation). Known bugs and complaints lists the rest.

### Interface direction

The interface is a dark, cold metal-and-glass design with five sections, a left column that sets the scope, and a button strip that always shows what the face buttons do. The screens are drawn on the design boards, copied to `docs/design/` (originally an online design canvas, id `T7dAd5vtTo8RNFVzD39XX9`). This direction was agreed on 2026-12-12 and replaces the earlier quiet, motionless one.

**Screen hierarchy**

| Level | Screens |
| --- | --- |
| Sections (L1/R1) | Home, Apps, Files, Tools, Settings |
| Left column | Apps and Files: device rail. Tools: tool list. Settings: section list. Home has no left column. |
| Content | Home: pinned apps in a row on a reflective floor. Apps: 5x3 icon grid. Files: folder list under a breadcrumb track. Tools: hard disk manager, text editor, hex viewer, start disc, console info, power off. Settings: Display, Controller, Launch keys, App library, Network, Language, About. |
| Overlays | Options menu, confirm prompt, help, video mode check |

> **Changed:** the Tools section is removed; the sections are Home, Apps, Files, Settings (D24). Apps has no left column; its device filter is in the Options menu (D21). The Files rail lists devices only, with no "All devices" row (D22). Settings groups as built: Display, About this console, Power (#674, #704); the other groups on the board are open item O5.

**Home and pinning**

- Home is the first screen and shows the pinned apps. With nothing pinned, the launcher opens on Apps.
- An app or ELF is pinned from its Options menu in Apps or Files. Pins are saved in the config file beside the ELF.
- A pin can carry a held-at-boot launch key, shown under its title.
- Square picks up a pin; Left and Right move it.
- There is no recently-launched list, because it would write to the boot device on every launch.

> **Changed:** pins are `pin=<path>` lines in `launcher.cfg` (D54). The held-at-boot launch key on pins is on hold (D32). A held pin keeps its own turning angle (D30).

**Controller map**

| Input | Action on every screen |
| --- | --- |
| D-pad, left stick | Move focus. In Apps and Files, Left / Right move the focus between panes and Up / Down move inside the focused pane. |
| Cross | Launch, open, choose |
| Circle | Back, up one folder, close |
| Triangle | Options for the focused or marked items |
| Square | Mark; on Home, reorder |
| L1 / R1 | Previous or next section |
| L2 / R2 | Unassigned |
| Start | Go to Home |
| Select | Help |
| Right stick | Scroll quickly |

> **Changed:** L2/R2 stay unassigned on every page (D17, D18). The on-screen keyboard uses its own mapping (D27).

The confirm button follows the ROM region (Circle in Japan, Cross elsewhere), with a setting to swap it. Every action is reachable without a keyboard.

**Look**

- Palette: four cold colour sets, selectable in Settings. Steel is the default: ground #07090C to #1C232B, text #D6DCE1, secondary text #8E99A3, focus #B9CBD9. The others are Ice, Gunmetal and Cobalt.
- Surfaces: brushed-metal bands sit behind the section bar and the button strip. Rows, tiles and panels are glass panes.
- Gradients: thin bands of 3 to 7 px at the edges of a surface. The ground is flat except for the top and bottom 16%.
- Texture: scanlines, faint scratches and a vignette over the whole frame, drawn on hardware as one tiled noise texture.
- Corners: 2 px.
- Glass has no background blur.
- States use shape as well as colour: filled square for ready, turning outline for reading, pulsing outline for spinning up, dash for empty.

> **Changed:** frame buffers are 16-bit with the static chrome baked once at full precision (D43). Stripes and scanlines are removed for now (D50). The vignette stays and must be drawn smooth (D51). On the console, gradients band in 16-bit colour (open item O3).

**Type and layout**

- Typeface: IBM Plex Sans is proposed; Atkinson Hyperlegible and Titillium Web are the alternatives on the canvas. All are OFL. Open question 11.
- Sizes on the 960x540 grid: 16 px for primary text, 14 px for secondary text, 20 to 28 px for titles.
- Fonts are pre-rasterized at build time into 4 bpp glyph atlases and drawn as batched sprites. Japanese comes from rom0:KROM on demand.
- Grid: 960x540 with a 5% safe margin. The left column is 190 px, list rows are 24 px and the button strip is 34 px.

> **Changed:** question 11 is decided: IBM Plex Sans, kept at 4 bits per pixel (D53). The 960x540 UI is scaled to each video mode's buffer (D34).

**Motion**

- Icons turn continuously; the focused one turns faster.
- Home has drifting particles and light shafts, and its row eases to a new focus in about 0.3 s.
- The focused title carries a slow light sweep.
- Overlays dim the area between the metal bands; the bands stay lit.
- A Motion setting offers Full and Reduced.
- The section-change motion is not designed yet.

* Smoothness is a requirement: every animation advances on every field (59.94 or 50 Hz) with no dropped or repeated fields. Animations are timed in seconds, so they last the same at both rates, and they ease in and out.
* The launcher fades in from black when it starts, over about 0.4 s. Input is live from the first field of the fade, so the fade does not delay the first usable frame.
* Launching an app fades the screen to black over about 0.3 s. The fade runs while the ELF is opened and its header is checked, and the hand-off happens when both are done.

> **Changed:** navigation motion runs twice as fast as the boards (D31). The section-change motion exists as a proposal that techwritescode has not judged (O1). Display > Icon animation can stop icon animation and turning (D40).

**Behaviour**

- Nothing is modal except the overlays. Copy and probe progress stays in the button strip, so lists remain usable.
- Prompts that delete or change the video mode start with focus on the safe choice.
- Apps and Files have two panes: the device rail on the left and the main pane (file list or app grid). Left / Right move the focus between panes; Up / Down move inside the focused pane.
- In the rail, Up / Down change the device, and Right or Cross enters the main pane.
- In the Files list, Left returns to the rail.
- In the Apps grid, Left / Right move between columns, and Left from the first column returns to the rail.
- The current row of the pane that does not have the focus stays lit and has no focus frame.

> **Changed:** Apps no longer has a device rail, so the two-pane rules apply to Files only; the Apps grid takes the full width (D21). The same Up/Down rule applies on every page (D18). The Files rail skips devices that are not ready (D23).

**Consequences for other sections**

- Screens with animated icons redraw every field. The dirty-flag idle in Hardware-specific optimizations applies only to Files, Tools and Settings.
- Dark gradients in 16-bit colour can band. GS dithering on these palettes needs a hardware check before the Display layout is fixed.
- Whether apps without an icon.sys show a glass cube, or every model sits in a glass case, is undecided.

> **Changed:** apps without an icon.sys show the glass cube (question 22, #651). The cube's look is set in D45 to D49.

### Storage inventory and concurrency

The frame thread never calls into a device and never waits on one. A custom IOP monitor module owns device state and pushes a status table into EE memory by SIF DMA. EE broker threads talk to the IOP only through asynchronous RPC with timeouts. Workers yield cooperatively, and the frame thread preempts everything by priority.

[A diagram of the storage inventory architecture (EE threads, IOP monitor) was embedded here and is not part of the export. See `architecture.md` for the structure as built.]

Device state flows up from the IOP by DMA; requests flow down only through the brokers.

#### Where the existing launchers block

All four run a single-threaded EE loop that issues blocking SIF RPC (fileXio, loadfile) from the UI path. A driver stall therefore becomes a UI freeze.

| Launcher | Blocking point | Effect |
| --- | --- | --- |
| wLE | `loadUsbModules()` runs synchronously before pad init, then `delay(3)`, a NOP busy loop (main.c:665) | About 0.5 to 1 s of dead boot \[inferred from the instruction count\] |
| wLE | `getDir()` runs blocking dopen/dread on the main loop; HDD modules load synchronously on entering hdd0: | The list freezes on slow devices; wLE #31 reports extreme slowdown |
| wLE | `uLE_cdStop()` every main-loop iteration; PS2Net init | A CDVD RPC every frame; "Loading NetFS" hangs |
| LaunchStation | USB probe up to 4 x 600 ms; first `fileXioGetStat("usb0:/")` | Up to 2.4 s stall; an intermittent hard hang with no known cause |
| LaunchStation | Library scan holds the UI; DESR dvr\_hdd0 | Settings blocked (#394); freeze (#454) |
| wLE R3Z | `loadDeviceStackForPath()` on navigation \[inferred synchronous\]; USB re-enumeration wait after IOP reset | A stall on first entry to each device |
| wLE R3Z | Switching between MX4SIO and MMCE needs an IOP reboot; disc poll every frame | The reboot is a full stall |

#### Three layers

1. **IOP storage monitor (custom IRX):**
   - Registers with `bdm_RegisterCallback` (present in ps2sdk `iop/fs/bdm/include/bdm.h`) for connect and disconnect events from USB, MX4SIO, ATA and i.LINK.
   - Polls memory-card ports, MMCE and the CDVD tray on its own timers, and probes the HDD with ATA IDENTIFY under a timeout.
   - Keeps one state machine per device: absent, probing, mounting, ready, slow, unresponsive, removed.
   - On every change, writes a compact table (state, generation, fs type, capacity, last error, last op latency) to an EE buffer with `sceSifSetDma`, writing a sequence word last.
   - Each device class gets its own IOP thread, so a wedged driver stalls only its own probe.
   - Also serves batched directory reads (N entries per RPC) and chunked copies, so the EE issues one RPC per batch instead of per entry.
2. **EE broker threads:**
   - One broker per RPC server (monitor, fileXio, loadfile). ps2sdk clients allow one outstanding call each: fileXio's async mode is a single `FXIO_NOWAIT` slot drained by `fileXioWaitAsync`.
   - A broker pops a request, calls `SifCallRpc` with `SIF_RPC_M_NOWAIT` and an end function that signals its semaphore, then blocks in `WaitSema`. The EE runs other threads while the IOP works. (sifrpc.c waits on a semaphore, not a spin.)
   - Every request arms a `SetAlarm` timeout. On expiry the broker reports a timeout and quarantines the device.
   - An RPC cannot be cancelled on the IOP, so a quarantined device gets no new requests. Recovery is the device's own state returning to ready, or a user-chosen IOP reset of that driver stack from the rail.
3. **EE frame thread and workers:** described in the next section.

> **Changed:** the IOP monitor is the only caller of the memory card manager while idle and reads card free space itself (D58). USB free space comes from the monitor calling the `mass` driver's devctl through a wrapped ROM ioman `AddDrv`, with no iomanX (D59).

#### EE scheduling

The EE kernel preempts only by priority, and threads of equal priority do not time-slice. The model uses that directly:

| Thread | Relative priority | Wakes on | Gives up the CPU by |
| --- | --- | --- | --- |
| Frame | Highest app priority | Vblank-start interrupt handler calls `iSignalSema` | `WaitSema(vblank)` after kicking GIF DMA |
| Brokers (one per RPC server) | Below frame | Request-queue semaphore or the RPC end function | `WaitSema` on queue or completion |
| Workers (N, one shared priority) | Below brokers | Job-queue semaphore | Budget checkpoints calling `RotateThreadReadyQueue(prio)`; `WaitSema` when the queue is empty |
| Idle | Lowest | n/a | n/a |

- **Frame thread:**
  - Budget is one field: 16.7 ms at 59.94 Hz, 20 ms at 50 Hz.
  - Each field it reads the monitor table (uncached mirror, sequence word first), drains the result ring, reads the pad from padman's DMA area (non-blocking), and rebuilds the GIF packet only if something is dirty.
  - It never issues RPC.
- **Preemption:** the vblank handler's `iSignalSema` makes the frame thread ready, and the kernel switches to it on return from the interrupt. UI latency therefore needs no cooperation from workers.
- **Worker checkpoints:** long loops (sorting 2,048 entries, parsing icon.sys batches, CRC, decompression) compare COP0 Count against a slice (for example 294,912 cycles = 1 ms) and call `RotateThreadReadyQueue` when it expires. This is for fairness between workers.
- **Alarm round-robin:** an optional periodic `SetAlarm` handler calls `iRotateThreadReadyQueue(worker prio)`, which time-slices code without checkpoints. Recommendation: build it, keep it off by default, and switch it on if profiling shows a worker starving. It costs one interrupt per tick; alarm units are HSYNC.
- **Synchronization:** single-producer, single-consumer rings with sequence numbers. Tiny critical sections use DI/EI. No lock is ever held across a SIF call.
- **Cancellation:** every request carries a generation id. Navigating away bumps it, brokers drop stale results, and workers check it at checkpoints.
- **Cache:** SIF buffers are 64-byte aligned and written back or invalidated around DMA. The status table is read through the uncached mirror.

#### Device policy

| Device | Detected by | Slow or unstable case | Policy |
| --- | --- | --- | --- |
| USB (BDM) | bdm connect callback | Slow enumeration, flaky sticks, first-stat hang | No fixed waits. Streamed listing, per-op timeout, quarantine on timeout. |
| MX4SIO | Probe at boot if allowed by config, else on request | Long SD init; shares SIO2 with MMCE | The monitor arbitrates one SIO2 owner per port; switching reloads only that stack and is shown as a user action. |
| MMCE | mmceman status | Card switch latency (ISR #71) | Refresh on change event. |
| HDD (APA or exFAT) | DEV9 type check, then ATA IDENTIFY in the background | Spin-up of several seconds | Shown as "spinning up" in the rail; nothing waits on it. |
| Memory cards | mcman port status poll, about 1 s | Insert, remove, unformatted | Events only; no full re-list unless the generation changes. |
| CDVD | Tray and disc status polled at a low rate on the IOP | Disc spin-up | Mount when the disc is ready; no per-frame CDVD RPC. |
| Network (host:, UDPFS) | Started on first use | Link and peer latency | Connect with a timeout; never at boot unless booted from host:. |

> **Changed:** for the prototype only memory cards and USB are built; network is out for now (D1, D9). host: appears only when the launcher is started from host: (D57).

Directory listings stream: entries render as batches arrive and sort incrementally on a worker. Copies are a double-buffered pipeline (read the source while writing the destination) with chunk-level cancel and progress in the button strip.

### App library and icons

techwritescode (2026-12-12): the launcher finds ELF files automatically, as LaunchStation does, and apps that meet the ps2build PSU standard show their icons, as the system browser shows saves.

#### What counts as a PSU-standard app

The ps2build PSU page defines the container only: a flat run of entries, each a 32-byte header padded to 1024 B. It says a PSU carries the folder's `icon.sys` so the folder keeps its icon when unpacked. It sets no folder layout, ELF name, icon.sys type or install path. This plan therefore treats an app as PSU-standard when its folder is what a PSU unpacks to (open question 22):

- **Folder:** one or more ELFs, an `icon.sys` with magic `PS2D`, and the icon files that icon.sys names for its list, copy and delete views.
- **icon.sys:** gives the title (Shift-JIS, two lines split at `nlOffset`), the four background corner colours, three light directions and colours, and the ambient light (ps2sdk `mcIcon`).
- **List icon (.icn):** gives the mesh with one position set per animation shape, a normal, UV and colour per vertex, the animation keys, and a 128x128 16-bit texture, raw or run-length packed.
- **Anything else:** an ELF outside such a folder gets a generic glyph and its folder or file name. A malformed icon.sys or .icn falls back to the glyph and never stalls the list.

#### Discovery

- **Scope:** every ELF on every ready volume, not only `APPS/` and `BOOT/` (techwritescode, 2026-12-12). These two are walked first, so the usual apps appear before the rest of the walk ends. Limits and skipped folders are in Discovery cache.
- **Trigger:** a device-ready event from the IOP monitor queues a scan of that device on a worker thread. The directories are read by the IOP walker, option (c) in Walk implementation, which returns packed batches under that device's timeout, so a slow or unstable device delays only its own entries.
- **Cache:** results persist per volume, keyed by the volume's identity, and are drawn on the first frame. Discovery cache below has the design.
- **Titles:** icon.sys title first, then OPL-style `title.cfg`, then the folder name (open question 20).
- **Cost:** spotting an icon.sys is one extra directory entry per folder, already in the listing. The icon file is read only when its tile is about to scroll into view, so a full library adds no reads at boot.

> **Changed** (2026-12-13, #725): as built at main `950808d`, discovery runs on the EE worker through fio RPC. techwritescode asked for it to move to the IOP (D60).

#### Discovery cache

Recommendation: cache, then revalidate in the background. The whole-volume walk is the costly part: every directory costs at least one cluster read, and the console's USB port is full-speed USB 1.1 (12 Mbit/s). With a cache the library is complete on the first frame and the walk becomes background work that nothing waits on. techwritescode's model holds: each cache block is keyed by a volume identity, so blocks for volumes that are not attached are skipped with no I/O.

**Volume identity.** The IOP monitor reads it when the device connects; no driver changes are needed.

| Volume | Identity key | Source |
| --- | --- | --- |
| FAT or exFAT over BDM (USB, MX4SIO, i.LINK, ATA exFAT) | Volume serial number + partition sector count | Partition boot sector, read through the BDM block device: offset 0x27 (FAT12/16), 0x43 (FAT32), 0x64 (exFAT) |
| APA HDD | Drive model + serial + total sectors | ATA IDENTIFY (0xEC) through atad's `sceAtaExecCmd` |
| PFS partition | Drive key + partition name + creation time | APA partition header `created` field |
| Memory card | Port and slot + card size + root-listing fingerprint | No serial exists. Within a session, mcman's getInfo already reports "same card" or "new card" |
| MMCE | Port + current card number + root-listing fingerprint | mmceman exposes card and channel numbers and a game ID, no SD serial |
| Disc, host:, network | Not cached | Disc boot reads SYSTEM.CNF; network starts only on use |

The root-listing fingerprint is a hash of the names, sizes and times in the volume's root directory, which costs one directory read. It is good enough to pick a block; the per-entry checks below catch a wrong match. Keying by volume rather than port means a stick moved to another port or reader keeps its block.

**Cache contents:** a versioned binary file. A header, then one block per volume: its identity, the generation of its last full walk, and per ELF the path, size, mtime, title, icon flag and a checked ELF header (EE ELF32, MIPS, executable). About 100 B per ELF. It loads with one read and needs only pointer fix-ups.

**Revalidation, per present volume, in the background:**

1. Frame 1: draw the cached entries of every volume whose identity matches.
2. Stat every cached ELF (size, mtime) in batches under the device's timeout. A missing file drops out; a changed one has its header and icon re-read.
3. Walk the whole volume at idle priority to find new ELFs, yielding between directory reads. User file operations and launches preempt it. New entries merge in as batches arrive.

Directory times cannot shortcut step 3. FatFs, the FAT/exFAT driver here, does not change a directory's time when a child is created or deleted, and other systems that write the volume vary. An unchanged directory time therefore does not prove an unchanged subtree, and a full walk is the only reliable way to find new files. Whether it runs every boot or only for new volumes and on request is open question 23.

**Walk limits:**

- Match `.elf` case-insensitively. The header is checked lazily before the entry becomes launchable.
- Depth cap 8 and 4,096 ELFs per volume by default, both settable in the optional config. A volume that hits a cap shows as partly scanned.
- Skipped: `System Volume Information`, `$RECYCLE.BIN`, `.Trashes`, `.Trash-*`, `.Spotlight-V100`, `.fseventsd`, and OPL's `DVD/`, `CD/`, `ART/`, `CFG/`, `CHT/`, `VMC/`, `THM/` and `LNG/` (game images and assets). POPS is open question 24.
- APA HDD: each PFS partition needs its own mount, which is slow. By default only `__common` and partitions named in the config are walked (open question 25).

**Where the cache lives and what writing it costs:**

- One file beside the ELF, next to the optional config. It is written at most once per session, only when its contents changed, and atomically (temp file, then rename), the same way as safe replace.
- On a memory card boot, writes are slow and every rewrite erases flash blocks (the card erases 16 pages at a time). Writing only on change limits that to boots where something changed. The file is capped at 64 KiB on a memory card; past the cap, the blocks of volumes seen least recently are dropped.
- A launch never waits for a pending write. If the user launches first, the write is dropped and the next boot finds the change again.
- Read-only boot media (disc, host:) keep the cache in memory only.
- The alternative is a cache file on each volume. Writes on USB and HDD are cheap and the block travels with the device, but the launcher would write into every drive it sees. Recommendation: one cache on the boot device (open question 26).

> **Changed:** the cache is written before a launch only when its contents changed (D56). Where the file actually lands is open item O9.

**A cached ELF that has gone:**

- Until validation reaches it, the entry shows normally. On launch, the launcher opens the file and checks its header before it tears anything down (no IOP reset, no module unload). If the open fails, the tile is marked missing in place, a one-line notice names the device, and the volume is queued for revalidation. Nothing else on screen moves.
- If the file exists but changed, the launch uses the file as it is now and the entry is updated.
- If two volumes share an identity (a cloned stick), the stat mismatches mark the block stale and the volume is walked again.

#### Walk implementation: filesystem API or raw FAT

techwritescode asked whether reading the FAT directly would beat the filesystem API. There are three ways to walk a volume:

| Option | Device reads | EE and IOP traffic | Covers | Build cost |
| --- | --- | --- | --- | --- |
| (a) EE drives fileXio: dopen, then dread per entry | FatFs reads directory sectors through BDM's cache in 4 KiB blocks | One RPC per entry. dread already returns size and mtime, so no extra getstat | Every device | None |
| (b) IOP walker reads raw blocks through the BDM block device and parses FAT itself | One read per directory cluster run (often 16 to 32 KiB), FAT read in spans, reads issued in LBA order | Batches streamed by SIF DMA | FAT12/16/32 and exFAT on USB, MX4SIO, i.LINK and ATA exFAT. Not memory cards, PFS, MMCE (its filesystem runs on the MMCE device) or network | Read-only parser: BPB, FAT chains, LFN with checksum and 8.3 fallback; exFAT entry sets with checksums and NoFatChain runs. Listing needs neither the allocation bitmap nor the up-case table |
| (c) IOP walker on iomanX: dopen and dread on the IOP, packed results to the EE | Same as (a) | One RPC per batch | Every device | Small. It is the IOP monitor's batched directory read in Hardware-specific optimizations |

fileXio's own getdir is one RPC per directory, but it sends one SIF DMA per entry, drops mtime and caps names at 128 characters, so it is not used.

**Where the time goes:** (c) removes (a)'s per-entry RPC round trips. Those cost EE and IOP time, not device time. Device time depends on how many read commands reach the device. A USB mass-storage read is a command, a data phase and a status phase on a full-speed bus, so for small reads the fixed per-command cost dominates. ps2sdk's BDM cache fills 4 KiB blocks into a 128 KiB cache, so FatFs's walk issues about one command per 4 KiB of directory data, plus FAT lookups. (b) can fetch a whole cluster or a contiguous run per command. The same applies on MX4SIO, where a multi-block SD read spreads the command cost.

**Coherence for (b):**

- It reads through the same block device FatFs uses, so it sees every write FatFs has passed down. BDM's cache invalidates on write.
- FatFs holds a one-sector window per volume that can carry unwritten directory or FAT data until a file is closed, and bdmfs\_fatfs does not implement sync. The monitor starts a raw walk on a volume only when no file on it is open for writing, and pauses the walk while one is.
- Any parse error (a bad entry-set checksum, a FAT chain that loops or leaves the volume) stops the raw walk on that volume and falls back to (c).

**Decided (techwritescode, 2026-12-12):** discovery uses (c), the IOP walker on iomanX that returns packed batches. Raw FAT/exFAT parsing (b) is the fallback, built only if (c) fails the gate below. (a) is measured only as the baseline.

**Gate for switching to (b):** on the test tree below, a cold full walk with (c) on USB or MX4SIO takes more than twice as long as reading the same directory and FAT bytes in 64 KiB sequential commands on that device (step 3's floor), or the walk pushes any EE frame past one frame. Either failure means command overhead dominates, which is the cost (b) removes. If (b) is then built, it is measured the same way and kept only if it beats (c) on that device; (c) stays the path for every other device.

**Measurement:**

1. Test tree, generated on a PC and written identically to FAT32 and exFAT: 2,000 directories to depth 6, 20,000 files with mixed short and long names, 300 ELFs.
2. Media: one USB stick, one SD card in MX4SIO, one exFAT HDD over ATA.
3. Device floor: read 8 MiB as 4 KiB commands at scattered LBAs, then as 64 KiB sequential commands. The gap is the per-command cost of that device, and the sequential rate is the floor the gate compares against.
4. Walk each tree with (a) and (c), five cold runs each (replug or power cycle so the BDM cache starts empty). (b) joins only if (c) fails the gate.
5. Record per run: time to the last entry, entries per second, read commands issued and sectors per command (counted in a block-device wrapper), IOP CPU time, and the worst EE frame time during the walk, which must stay within one frame.

#### Icon rendering

- **Look:** matches the system browser: lit by the icon.sys lights, animated through its shapes, over its background gradient. LaunchStation draws a save's icon only in a viewer panel, unlit and still; neither wLE nor R3Z draws 3D icons.
- **Per frame, per visible icon:** blend vertex positions between the current two animation shapes, transform, light and clip, then send textured Gouraud triangles on PATH3. The vector work runs on VU0 first (Hardware-specific optimizations).
- **Hidden surfaces:** triangles sorted far to near per icon. Tiles never overlap, so no Z buffer is needed; a Z16 buffer at 960x540 would cost 135 pages (1,105,920 B).
- **Textures:** 128x128 PSMCT16, 32,768 B (4 pages) each. A 5x3 grid of icons takes 491,520 B of the 1,982,464 B left in the recommended layout, which leaves 1,490,944 B for font atlases and CLUTs. RLE decode runs on a worker into an EE-side LRU; only visible icons are resident in VRAM.
- **Never blocks a frame:** a tile shows its glyph until its texture is uploaded, and an icon that fails to parse stays a glyph.
- **Size cap:** the icon reader and renderer are not needed for the first frame, so they can sit outside the packed boot ELF if question 9 sets a tight cap.

> **Changed:** real save icons are drawn with plain rotation only, no custom view matrix (D52). The vertex limit is 6,144; icons over 2,048 vertices draw only when focused (#732).

### Display

1080i fits only in field mode, at 540 lines per field, and the 4 MiB of GS memory forces a choice between double buffering and full horizontal resolution. The recommended default is a 960x540 16-bit field buffer, double-buffered and magnified 2x horizontally. Open question 10 asks you to pick.

> **Changed:** the default mode is 480i (D35). The modes and their buffers are in D34; question 10's layout applies to 1080i only.

#### Mode setup

- ps2sdk's graph library lists 1080I as SetGsCrt mode 0x51, 1920x540 per field, and forces interlace. It also waits 2.5 ms after clearing SMODE1 PRST for HD modes (`ee/graph/src/graph_mode.c`). That wait is a boot cost, so GS setup runs once, early.
- Field mode (FFMD=1) shows the same 540-line buffer in both fields. The UI gets 1080i timing with no interlace flicker, at 540 unique lines.
- Display width is set through MAGH. Integer magnification gives 1920, 960 or 640 framebuffer widths. \[Exact DW and MAGH values to verify on hardware.\]

#### VRAM budget (4,194,304 B, 8 KiB pages)

| Layout | Pages per buffer | Buffers | VRAM used | Left for atlases and CLUTs | Trade-off |
| --- | --- | --- | --- | --- | --- |
| 960x540, PSMCT16, MAGH x2 (recommended) | 15 x 9 = 135 | 2 | 2,211,840 B | 1,982,464 B | Tear-free; glyphs drawn on a 2:1 texel grid |
| 1920x540, PSMCT16 | 30 x 9 = 270 | 1 | 2,211,840 B | 1,982,464 B | Sharpest text; single buffer, so redraws must land in vblank or show tearing |
| 640x540, PSMCT32, MAGH x3 | 10 x 17 = 170 | 2 | 2,785,280 B | 1,409,024 B | 32-bit colour; coarsest horizontal grid |
| 1920x540, PSMCT32 | 30 x 17 = 510 | 1 | 4,177,920 B | 16,384 B | Not viable |

Page counts use 64x64 pages for 16-bit and 64x32 for 32-bit formats. 16-bit colour with GS dithering is assumed for the dark palette in the Interface direction section. Its edge gradients may band, which needs a hardware check before the layout is fixed.

App icons take 32,768 B each from the space left for atlases; the App library and icons section gives the budget.

#### Fallback when the display cannot take 1080i

The PS2 reports nothing about the cable or display, and HD modes need a component (YPbPr) path. Composite, S-video and RGB users, and some HDMI adapters, get no picture at 1080i. \[The component-only claim is inferred; verify per adapter.\] The plan uses four escape routes:

1. **Held-button override:** the first frame goes out in the configured mode. If a reserved button is held when padman first reports the port ready, the launcher drops to SD (480i or 576i by ROM region) or to 480p, and saves nothing.
2. **Config file:** a `video=` line in the optional file beside the ELF overrides the default.
3. **Settings change:** a new mode applies with a 10-second confirm prompt and reverts if it is not confirmed.
4. **Mode list:** 1080i, 720p (0x52 in graph\_mode.c), 480p, and 480i/576i.

> **Changed:** the escape routes as built are in D36 to D38. Composite cables carry only 480i/576i; the owner's console test setup is composite and an HDMI adapter (#708, #709).

Open question 12 asks whether 240p/288p belongs in v1.

### Load-time plan

The new launcher wins by drawing an interactive frame before loading any driver it does not boot from, and by keeping the boot ELF small. All three measured competitors reset the IOP and load 7 to 9 modules first; two also block on USB before the pad works. No published boot timings exist for any of them, so the comparison has to be measured (method below).

#### How each competitor spends its boot

| Launcher | Packed ELF | Packer | IOP reset | Modules before UI | Other boot costs |
| --- | --- | --- | --- | --- | --- |
| wLE `latest` | 499,780 B (unpacks to 1.62 MB image plus 1.76 MB BSS) | ps2-packer LZMA | Yes, unconditional | iomanX, fileXio, AllowDVDV, SIO2MAN, mcman, mcserv, PADMAN, cdfs. Then usbd, bdm, bdmfs\_fatfs and usbmass\_bd before pad init, and ps2kbd by default. | `delay(3)` busy loop; font, language and JPEG skin loads; HDD stack if booted from hdd |
| LaunchStation b1290 | 2,006,832 B | ps2build pack | Yes | 9 basic modules plus the boot device's stack | About 55 IRX and mbedTLS, libpng and libjpeg in the image; USB probe up to 4 x 600 ms; fade-in before scans |
| wLE R3Z v4.80 | 456,788 B | ps2-packer | Yes, in a loop | 8 basic modules plus vmcman plus the boot device's stack | Waits for USB re-enumeration after the reset |
| uLE 190107 | Not measured | n/a | n/a | n/a | n/a |

On a memory card the ELF's bytes are probably the largest single cost. MagicGate cards are 2 Mbit/s nominal, so 250 KB/s is the ceiling; no measured mcman throughput was found. At that ceiling wLE's 488 KB is about 2 s of reading and LaunchStation's 1.9 MB about 8 s \[inferred from bandwidth, not measured\].

#### What makes the new one faster

1. **Boot ELF budget:** a hard size cap enforced in CI (open question 9).
   - The boot ELF holds only the core, the font atlases and the IRX needed before the first frame.
   - Secondary drivers ship either embedded or as a compressed bundle beside the ELF, read on demand (open question 6).
2. **One IOP reset, minimal set:** homebrew sio2man (so MX4SIO and MMCE can load later without another reset), padman, mcman/mcserv, iomanX, fileXio and the monitor IRX.
   - The boot device's stack loads next, on the broker thread, after the first frame.
   - Skipping the reset when inherited modules are usable (OSDMenu does not reset) is open question 7.
3. **First frame first:** GS init and the first frame come right after the reset. Pad input is live from the first frame on which padman reports the port ready.
   - No busy waits, no fixed delays and no per-frame CDVD RPC.
4. **No boot-time file reads beyond the config:** fonts and strings are in the ELF. The beside-ELF config is one stat and one read, done before GS init because it can set the video mode.
5. **Small image, small BSS:** large buffers (copy pipeline, directory pages) are allocated on first use. Nothing runs in global constructors.
6. **Packer by measurement:** LZMA, LZ4 and stored are benchmarked per boot medium. The previous loader reads the whole ELF before ExecPS2, so decompression cannot overlap the main ELF's read. A sidecar bundle can overlap: read chunk n+1 while decompressing chunk n.

> **Changed:** question 7 is decided (always one reset) and question 6 is decided for now (all IRX embedded) (#663). The packed ELF cap is about 330 KB (D64). Measured on the console in the `keep-iop` diagnostic start: GS ready 3 ms, first frame 218 ms, input ready 253 ms (#711).

#### Measurement method

- **Definition of loaded:** the first vsync on which the interactive UI frame is displayed and a pad press would be acted on in that frame.
- **Common start marker:** a tiny shim ELF, the same for all five launchers, launched from FMCB, PS2BBL and OSDMenu in turn.
  - It sets GS BGCOLOR to a marker colour, then loads the target with ps2sdk's elf-loader, so every launcher starts from the same IOP state and the same argv.
- **Hardware timing:** capture the video output at 59.94 Hz and count frames from the marker colour to the first frame of the target's UI (±16.7 ms).
  - All five run in the same SD or 480p mode for this comparison, because the others cannot output 1080i. The new launcher is also timed at 1080i separately.
  - Input-ready for the others: hold Down from the shim onward and record the first frame where the cursor moves. Launchers with edge-triggered pad handling are approximated with a press at fixed offsets.
- **In-process timing (new launcher only):** COP0 Count deltas at entry, IOP reset done, GS ready, first frame, input ready and boot device ready. They are kept in memory and printed after boot over udptty or SIO. Count is not assumed to survive ExecPS2.
- **Matrix:**
  - Media: mc0 (one card model), USB (one named stick), MMCE and HDD.
  - Consoles: one fat (SCPH-3000x or 5000x) and one slim (7000x or 9000x).
  - Runs: 10 cold boots per cell; report median and max.
- **PCSX2:** for regressions only (`-batch -fastboot -elf`). Milestone words go to a fixed EE address and are read through PINE. Its I/O timing does not match hardware, so no headline numbers come from it.

### C++ subset and runtime

The recommendation is C++20 with no exceptions, no RTTI, no hosted standard library and no general-purpose heap on hot paths. Size and boot time come from what is left out. ps2build's LLVM EE toolchain ships libc++: coroutines, std::cout, threads and futures run in PCSX2, while exceptions and thread\_local in app code are unsupported. The plan keeps to freestanding headers for size.

| Area | Recommendation | Reason |
| --- | --- | --- |
| Exceptions | `-fno-exceptions`; errors as return values (a small `Result<T, Err>`) | Unwind tables and the personality routine add size; no recoverable throw sites exist in a launcher |
| RTTI | `-fno-rtti`; no `dynamic_cast` | Type info per polymorphic class; screens and device drivers dispatch through tables or tagged unions |
| Static init and teardown | No work in global constructors; `-fno-threadsafe-statics`; no static destructors. The launcher never returns; it leaves through ExecPS2 or LoadExecPS2. | Boot order stays explicit, and no guard variables or atexit chains |
| Standard library | Freestanding headers only (`<type_traits>`, `<utility>`, `<cstdint>`, placement `<new>`, `<bit>`, `<span>` if header-only) | iostream, string and function pull hundreds of KB and allocate |
| Containers | Own fixed-capacity vector, ring buffer, intrusive list, small string, UTF-8 view | Bounded memory and no hidden allocation; matches techwritescode's existing no-STL practice |
| Allocation | Arenas by lifetime (boot, per-screen, per-directory page) plus fixed pools (copy buffers, RPC buffers). `operator new` without placement traps. | No fragmentation or malloc latency; buffers come pre-aligned for DMA |
| Async style | Threads plus queues with explicit state machines in v1. C++20 coroutines are possible later with promise-owned frames in an arena. | Coroutine frames need allocation and runtime glue that should not be on the boot path |
| Templates | Explicit instantiation for heavy templates; check symbol sizes in CI | Keeps the size budget honest |
| Build flags | `-ffunction-sections -fdata-sections -Wl,--gc-sections`, LTO, `-O2` for the frame and IO paths, `-Os` for cold UI code | Dead-code removal (wLE links an unused loader with no gc-sections) |
| C interop | ps2sdk headers in `extern "C"`; thin inline wrappers only where they remove boilerplate | No abstraction layer for its own sake (requirement 7) |

> **Changed:** ownership uses smart pointers (D2). C++20 modules are not available (D3). LTO is not used (D65).

The IOP monitor module is C, or C++ under the same rules if ps2build's IOP toolchain supports it. IOP C++ support is open question 13.

### Hardware-specific optimizations

The payoff is concentrated in four places: an IOP-side copy and listing path, PATH3 GIF DMA with idle frames, small CLUT font atlases, and uncached reads of the status table. VU0 macro mode does the 3D icon work first, and VU1 takes it over if VU0 misses the frame budget.

| Technique | Pays off for | Pick | Reason |
| --- | --- | --- | --- |
| Custom IOP monitor IRX with IOP-side copy | Copy throughput, UI stability | Use | Device-to-device copies stay on the IOP; data never crosses SIF to the EE and back |
| Batched directory reads on the IOP | Listing latency | Use | One RPC per N entries instead of one per entry |
| GIF PATH3, DMA channel 2 in chain mode | Frame time, code size | Use | A UI is sprites and text; packets go straight to the GIF with no microcode |
| Dirty-flag rendering | Frame time, GS idle | Use | On Files, Tools and Settings no packet is sent when nothing changed. Screens with animated icons redraw every field |
| 4 bpp CLUT font atlases (PSMT4), uploaded once | Boot VRAM upload, VRAM budget | Use | A full Latin atlas is a few KB of GS memory; colours are CLUT swaps |
| Scratchpad (16 KiB) for building GIF packets | Frame time | Use | Packets are built in SPR and DMA'd from SPR, with no D-cache writeback |
| Uncached mirror (0x20000000) for the SIF status table | Correctness, no cache maintenance | Use | The IOP writes it by DMA; uncached reads avoid stale lines |
| Uncached-accelerated mirror (0x30000000) | Streaming writes | Where measured | Only helps bulk writes not already built in SPR |
| 64-byte alignment and `pref` on hot arrays | Sorting, list walk | Use | Cheap; matches the D-cache line |
| MMI 128-bit ops (memset, memcpy, filename compare with `pcmpeqb`) | Boot BSS clear, sort | Use in a few routines | Small, local gains; the big copies are on the IOP anyway |
| VU1 via VIF1 (PATH1) | The same icon work, moved off the EE | Only if profiling needs it | Frees the EE for scans and input, at the cost of a microcode upload and a VIF1 packet path. Taken only if VU0 misses the frame budget with a full grid of animated icons. |
| VU0 macro mode | 3D icon shape blending, transform and lighting | Use first | Icon meshes are small; COP2 instructions run inline in the EE loop with no microcode upload. Profiled with a full grid of animated icons. |
| Relocatable link base (ps2-packer `-b`) | Exploit boot paths | Use | FreeDVDBoot reserves 0x84000 to 0x85FFF and 0x250000 to 0x29FFFF; Memdusa links at 0x01CF3400 |

> **Changed:** VU0, VU1 and the GS are free to use, and VU1 programs may be written in VCL (D42). The glass cubes are drawn on the EE, not VU1 (D45). At main `950808d` the code has no VU0/VU1 microcode and does not use the scratchpad: all geometry, icons included, is transformed on the EE and sent on PATH2 ([architecture.md](architecture.md)).

Each row marked "Use" gets a before-and-after number from the in-process timers. A technique stays only if its number moves.

### Open questions

The numbered questions and their answers are in [Open questions](#open-questions) at the top of this file.

### Sources and unverified claims

#### Not verified

- saildot4k/Launchstation: contents, license and last commit. The repo was unreachable on 2026-12-12.
- LaunchStation build 1305 or later. Build 1290 was measured; the original repo is gone.
- Any measured boot time, mcman read throughput, IOP reset time or R5900 decompression speed. None is published for any launcher; all must be measured.
- What FMCB 1.95x launch code and FHDB leave in IOP state, and the exact argv\[0\] formats for HDD-OSD/PSBBN and disc boots.
- That 1080i needs a component path and fails on composite, S-video and RGB; the exact DW and MAGH values for 1080i.
- ps2build's C++ runtime: C++ on IOP.
- Whether the upstream `ps2dev/fatfs` sets FF\_FS\_EXFAT=1 (upstream wLE's exFAT support was inferred from its modules).
- GitHub issue counts and response times. The GitHub API was not available here, so issues are cited by number from pages and changelogs.
- The uLE 190107 column's USB driver (usbhdfsd) and its eager IRX loading were inferred from the lineage.
- That "the content browser" means the system browser's memory card view. Icon triangle counts and the VU0 frame cost of a full grid; both must be measured.
- Discovery cache: FatFs not updating directory times on child changes (from FatFs's design; ps2sdk's FatFs copy is an external dependency not in the clone), ATA IDENTIFY through sceAtaExecCmd while the HDD stack is running, and whether a memory card root-listing fingerprint is stable across boots. All need a hardware check.
- Raw walker: BDM creates its 4 KiB block cache only for the whole-device block device; whether partition devices read through it, and the real per-command cost of USB and MX4SIO reads, were not checked.

#### Sources opened

- [ps2homebrew/wLaunchELF](https://github.com/ps2homebrew/wLaunchELF), [releases](https://github.com/ps2homebrew/wLaunchELF/releases), [issues](https://github.com/ps2homebrew/wLaunchELF/issues)
- [israpps/wLaunchELF\_ISR](https://github.com/israpps/wLaunchELF_ISR), [ISR issues](https://github.com/israpps/wLaunchELF_ISR/issues), [PSX-Place ISR resource](https://psx-place.com/resources/wlaunchelf-4-43x_isr.1112/updates)
- [saildot4k/wLaunchELF\_R3Z](https://github.com/saildot4k/wLaunchELF_R3Z), [R3Z thread](https://psx-place.com/threads/wle-r3z-your-end-all-be-all-wle-with-support-for-all-devices.50381/)
- [Diegoprofeta/Launchstation](https://github.com/Diegoprofeta/Launchstation) (mirror), [LaunchStation docs](https://nathanneurotic.github.io/Launchstation/), [PSX-Place resource](https://www.psx-place.com/resources/aio-launchstation.1819/), [official thread and end notice](https://www.psx-place.com/threads/aio-launchstation-official.51487/)
- [wLE versions thread](https://gbatemp.net/threads/differences-between-wle-versions.646016/), [wLE black screen thread](https://psx-place.com/threads/wlaunchelf-black-screen.49813/post-421945)
- [ps2sdk](https://github.com/ps2dev/ps2sdk) (ee/kernel/src/sifrpc.c, ee/rpc/filexio, iop/fs/bdm/include/bdm.h, ee/graph/src/graph\_mode.c, ee/elf-loader)
- [ps2-packer](https://github.com/ps2dev/ps2-packer)
- [PS2BBL](https://github.com/israpps/PlayStation2-Basic-BootLoader), [OSDMenu](https://github.com/pcm720/OSDMenu), [NHDDL](https://github.com/pcm720/nhddl), [bbnl](https://github.com/pcm720/bbnl), [Open-PS2-Loader](https://github.com/ps2homebrew/Open-PS2-Loader), [Neutrino](https://github.com/rickgaiser/neutrino)
- [FreeDVDBoot](https://github.com/CTurt/FreeDVDBoot), [OpenTuna payload](https://github.com/ps2homebrew/opentuna-payload), [funtuna-fmcb](https://github.com/parrado/funtuna-fmcb), [Memdusa](https://github.com/PSRewired/Memdusa)
- [PCSX2 CLI](https://pcsx2.net/docs/advanced/cli), [PINE](https://github.com/GovanifY/pine)
- [ps2tek memory card](https://israpps.github.io/ps2tek/PS2/IOP/SIO2/MemoryCard.html), [MX4SIO thread](https://www.psx-place.com/threads/mx4sio-sio2sd-sd-card-adapter-and-sd-driver-for-the-ps2-sio2-interface.29210/page-9)
- [ps2build PSU page](https://ps2build.dev/guide/community/psu); ps2sdk libmc.h (mcIcon); LaunchStation mirror dash\_lib.c, dash\_apps.c, dash\_icon3d.c and mc\_icon3d.c

ELF sizes come from release binaries parsed with header tools; none was executed. wLE `latest` BOOT.ELF sha256 begins f3b0f154. LaunchStation build-1290 begins c687561e. wLE R3Z `latest` begins a2af1196.
