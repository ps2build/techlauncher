# techlauncher documentation

techlauncher is a PS2 launcher and file manager (C++20, LLVM toolchain, built with ps2build) that replaces uLE, wLE and LaunchStation. The owner is techwritescode. These documents hold everything needed to continue the work without the tools that were used to start it.

## Start here

1. Read `conventions.md` first: how techwritescode wants work done, what needs their approval, and the code and writing rules. Then read `code-style.md` and apply it to every change.
2. Read `status.md` for what is on `main`, which branches are in flight and which findings are open.
3. Read the Decisions and Open questions tables at the top of `plan.md`; a decision there overrides the plan text, and techwritescode's own decisions also override the boards.
4. The boards in `design/` are the UI spec. Build what they show; where something cannot be built, leave it out and report it.
5. Read `architecture.md` before changing code; it maps the layers (EE `src/`, IOP `iop/monitor/`) and the threads.
6. Build and run the host tests as described in `build-and-test.md` before and after every change.
7. Check UI and storage changes in PCSX2 as described in `emulator-testing.md`; each instance needs its own memory cards.
8. Console runs follow `console-testing.md`. On its composite cable the test console shows only 480i/576i.
9. Read `hardware-findings.md` before touching the GS, DMA, memory card or USB paths; PCSX2 hides several of those faults.
10. Record every decision, finding and test result in the running log (Windshift ticket PS2-264 while it is in use) and update `plan.md` or `status.md` the same day.

## Documents

| File | Content |
| --- | --- |
| `README.md` | This index and the start-here list. |
| `plan.md` | The product plan: every settled decision with date and source, the numbered open questions with their status, other open items, and the plan text. |
| `architecture.md` | How the code is organised: layers, threads, the IOP monitor module, storage, rendering, config and cache files. |
| `build-and-test.md` | Building with ps2build, build outputs and sizes, and the host test harness in `tools/hosttest`. |
| `emulator-testing.md` | Running the launcher in PCSX2: the isolated instances, scripted pad input, memory card and USB images, captures. |
| `console-testing.md` | Running on the real PS2 through ps2rig and ps2link: addresses, launch arguments, video modes, power cycles, what can be read back. |
| `hardware-findings.md` | Facts measured on the real console and in PCSX2 that differ from documentation or from the emulator. |
| `status.md` | Merged work on `main`, in-flight branches, open findings and the next steps. |
| `reversible-decisions.md` | Decisions about the branches and pull requests of 2026-12-14 and 2026-12-15, who made them and how to reverse each one. |
| `conventions.md` | Working rules, approvals, code style, branch and commit naming, writing style. |
| `code-style.md` | The owner's general code style guide (engineering rules, C++ and C sections, STE100 writing rules, checklist). |
| `design/README.md` | Board list with every owner override per board. |
| `design/` | The UI design boards (HTML design canvases) that define every screen and motion. |

## Tools

| Folder | Content | Documented in |
| --- | --- | --- |
| `tools/make_font_atlas.py`, `tools/make_blue_noise.py` | Generators for `src/Assets/` | `build-and-test.md` |
| `tools/hosttest/` | Host test build scripts and stubs | `build-and-test.md` |
| `tools/emulator/` | PCSX2 instance run scripts, ini editor, input script maker | `emulator-testing.md` |
| `tools/cards/` | Memory card image listing | `emulator-testing.md` |
| `tools/usb/` | FAT32 test image builder and checker | `emulator-testing.md` |
| `tools/icondump/` | Console program that dumps card files to the rig log, and `.icn` decoders | `console-testing.md` |

## Sources and citations

| Form | Meaning |
| --- | --- |
| `cNNN`, `CNNN`, `#NNN`, "comment NNN" | Comment NNN on Windshift ticket PS2-264 (workspace PS2BUILD). The log runs from 589 to 735 (2026-12-12 to 2026-12-13); ids 684 and 685 do not exist in the list. |
| `file:line` | A file in this repository at main `950808d`. |
| Absolute `D:\...` paths | Folders on techwritescode's development PC (farm, rig, scratch worktrees). They are not in the repository. |

The design boards, the plan and the ticket log are copied into these documents as far as they are needed. Access to the ticket is useful for history; it is not needed to continue the work.
