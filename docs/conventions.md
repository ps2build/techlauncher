# Conventions

How techwritescode wants work on techlauncher done. This file is the canonical list of working rules for this project. The general code style guide is [code-style.md](code-style.md); apply it at every step (c589).
Use these rules with any tool or agent. `cNNN` is comment NNN on Windshift ticket PS2-264.

## People and communication

| Rule | Detail | Source |
|---|---|---|
| Name the owner "techwritescode" | Use only this name in replies, tickets, commits, docs and notes. Never write the owner's real name. | Owner rule |
| Keep user details private | Do not put the owner's name, email or project details in requests to outside services (headers, URLs, payloads) unless the owner asks. | Owner rule |
| Plain, direct writing | No filler, hype, emoji or exclamation points. Do not use "A, not B" contrast framing. Do not use the word "load-bearing". Do not restate the obvious as news ("here's the real X"). | Owner rule |
| Old SDK name | Do not write the old SDK project name (lower or upper case) in new work, except inside an existing literal path. The install root is ps2build's default directory. | Owner rule |
| Lists as tables | When a list is asked for, use a Markdown table unless the per-item detail is too long for cells. | Owner rule |
| Docs are reference | Documents state facts in tables, definitions and lists. Explanation belongs in tutorials. Use ASD-STE100 Simplified Technical English for comments and documents: approved words, active voice, short sentences, no hedges. | Owner rule |
| Push back | If a proposal is wrong, incomplete or badly timed, say so with the reason before building it. Give one recommendation, not a menu. Then do what the owner decides. | Owner rule |
| State unknowns | Write "not known" or "not verified". Do not guess and do not report unverified work as done. Report what was checked, how, and what was not checked. | Ticket practice, c600 onward |

## Approval gates

| Action | Rule | Source |
|---|---|---|
| Push `main` of ps2build/techlauncher | Allowed after each merge whose branch passed an independent verification. Standing approval from 2026-12-13. Does not cover force pushes. | c720, c721 |
| Push anything else | In-progress branches stay local. Any other push, other repos, making the repo public: ask first. | c720, c721 |
| Merge into `main` | Only after the branch passed an independent check (a second agent or person reads the diff and re-runs the tests and emulator checks). Changes the owner asked to see first (for example the vignette) also need their look on the console. | c721, c727, c729 |
| PR descriptions, issue text, release notes | Never write them unless the owner asks. The owner writes public text. | Owner rule |
| BIOS | Never distribute a PS2 BIOS. Do not put a BIOS, BIOS dump, card image or the owner's icons into the repo. | Owner rule, c733 |
| Downloads | Ask before any download (name the file, source and size). Example: IBM Plex Sans and Pillow were downloaded with approval. | Owner rule, c590 |
| Third-party code | A third-party driver or library needs licence review and the owner's approval before it comes in. | c657 |
| Writes to the owner's devices | Emulator runs use only the isolated emulator instances and their own card files. Console runs need the owner present (they read the screen and power-cycle). | c664, c681 |

## Read-only dependencies

| Item | Rule | Source |
|---|---|---|
| ps2sdk and its mirror | Frozen. Do not change them and do not propose edits to them. Mention a bug there once as information only. | Owner rule |
| The installed SDK packages (sdk-core, sdk-world, IRX modules) | Read-only for this project. Work around driver behaviour in launcher code (example: USB free space through the monitor, not iomanX; c705). | c700, c705 |
| ps2build and the toolchain | Use as they are. A missing feature (for example LTO with embedded IRX, C++20 modules) is reported to the owner, not patched from this project. | c678, plan |
| Other launchers (uLE, wLE, ISR, R3Z, LaunchStation, OSDMenu, PS2BBL, OPL) | Reference only for behaviour and known workarounds. Copy no code, tables, IRX sources, layout or naming. Record findings as facts with source pointers. | Plan, Reference policy |

## Tracking

| Rule | Detail | Source |
|---|---|---|
| One ticket | All launcher work is tracked on PS2-264 (Windshift workspace PS2BUILD). | c589 |
| Sync the same day | Every owner ask, decision, finding, test result and queued follow-up goes into a dated comment on PS2-264 in the same session. Quote the owner's words for decisions. | Owner rule, ticket practice |
| Comment format | Start with the date. State what was done, what was checked and how (build, host tests with counts, emulator, console), what was not checked, and what is open. | Ticket practice |
| Board overrides | A change that departs from a design board is recorded as "overrides the board" with the owner's words. | c597, c712 |

## Git

| Rule | Detail | Source |
|---|---|---|
| Branch name | `ps2-264-<intent>`, lower case, intent in a few words (example: `ps2-264-folder-rename`). | Owner rule |
| One worktree per branch | Work in a git worktree under `scratch/wt/<short-name>`, created from `main`. One emulator instance per worktree. | c668, c694 |
| Commit subject | Subject only. Imperative, 2 to 6 words, no prefix, no ticket key, no trailing period (examples: `Defer first USB size read`, `Rename folders in Files`). One topic per commit. | Owner rule, git log |
| Merge commits | `Merge <branch>` with `--no-ff` style merge commits on `main` (see `git log --first-parent main`). | git log |
| PR title (if a PR is used) | `PS2-264: <commit subject>`. The owner writes the body. | Owner rule |
| Line endings | Preserve every file's bytes. Repository text files are LF. Do not rewrite a file's line endings or whitespace when editing it. `launcher.cfg` keeps CR LF when the user's file has it. | c616, c700 |

## Code

### Language and build

| Rule | Detail | Source |
|---|---|---|
| C++20 on the EE | Flags in `ps2.yaml`: `-std=c++20 -fno-exceptions -fno-rtti -Wall -Wextra -fdata-sections -fno-threadsafe-statics`. LLVM toolchain. | ps2.yaml |
| C on the IOP | The monitor module (`iop/monitor`) is C. | c651 |
| Zero warnings | Every build must have zero warnings. | c589 onward |
| Release build | -O2, no -g, `--gc-sections`, stripped, packed. Keep -O2 for frame smoothness. | c677 |
| Size target | Packed ELF about 330 KB; investigate if it grows well past that. | c680 |
| No exceptions | Failure paths return values; recoverable failures log with a subsystem tag ("Shell: ...", "Config: ..."). | Owner rule |
| Smart pointers | Ownership through `std::unique_ptr` and `std::make_unique`. No raw owning pointers. Shared ownership needs a reason. | Owner rule, c589 |
| One concept per file | One header and one source per concept, `#pragma once`. ps2build has no C++20 module support. | c589, plan |
| Layers | `Core`, `Platform`, `Gs`, `Storage`, `Launch`, `Motion`, `Ui`, `Assets`. A layer never includes a higher layer. SDK and kernel calls stay inside `Platform` (or the layer that wraps that hardware) behind functions named for the operation. | c589, c699 |
| Types | Fixed-width aliases (`u8`, `u32`, `usize`, ...). `enum class`. `static_cast`/`reinterpret_cast` only. `nullptr`. `const` and `[[nodiscard]]` where they apply. | Code style |
| Naming | Types and functions PascalCase; private members `_camelCase`; public struct fields PascalCase; locals and parameters camelCase; constants and enum values SCREAMING_SNAKE. | Code style, src |
| Format | `.clang-format`: LLVM base, Allman braces, 4-space indent, 120 columns, left pointer alignment, indented namespaces. | .clang-format |
| Binary formats | Mirror the layout field for field with fixed-width types; byte order explicit; validate external data once at the boundary. | Code style |

### Structure

| Rule | Detail | Source |
|---|---|---|
| Two planes | Each function either orchestrates (reads as an outline of named steps, no platform calls or inline arithmetic) or does one concrete operation. Keep them apart. Express this through layer and package categories, never through file names such as `flow` or `steps`. | Owner rule |
| Clean and modular, no overcommit | Build what the current goal needs. No options, layers or parameters added "in case". | c589 |
| Ownership and stop paths | Every thread, timer and handle has one owner and a stop path. | Code style |
| Vertical spacing | Divide function bodies into paragraphs, one step each, one blank line between them. | Code style |

### Comments

| Rule | Detail | Source |
|---|---|---|
| No narrative comments | No block comments on design rationale, history or bug stories, in code or tests. Test names carry the meaning. | Owner rule |
| Allowed comments | One line, for a contract, units, an invariant, a specific `TODO:`, or a real tool/compiler/linker/hardware quirk that someone would otherwise reintroduce. About one comment per 150 lines. | Owner rule |

### UI

| Rule | Detail | Source |
|---|---|---|
| Boards are the spec | Build exactly what the design boards (`docs/design`) and the plan show: shapes, text, hints, states, motion. If something cannot be built, leave it out and report it. Never substitute an approximation or invent UI text. Only the owner's explicit changes override a board. | c597, c591 |
| Reusable primitives | Screens compose shared drawing primitives in `src/Ui/Widgets.h` (text, surfaces, labels, marks). A new shape becomes a named primitive there, not a one-off in a screen file. | c592, c602 |
| No explanatory text | Screens carry no explanatory sentences. No bottom-strip hint that repeats the L1/R1 hints in the top bar. | c589 |
| Motion in one place | Durations and curves are tokens in `src/Motion/Tokens.h`; no frame-counted timing. Navigation durations were halved by the owner (c712) and replace the boards' timings. | c686, c712, c716 |
| Test visuals on the console in 480i | The rig console uses composite; only 480i/576i show. Use PCSX2's software renderer to judge texture sampling; the hardware renderer hides defects. | c708, c730 |

## Verification

| Rule | Detail | Source |
|---|---|---|
| Separate implementer and verifier | One agent implements; a different agent verifies independently (reads the diff, rebuilds, runs host tests, runs the emulator scenario) and gives a verdict "safe to merge" or a list of findings with severity. | c694 onward |
| Evidence per change | Build exit code and warning count, host test names with check counts, emulator scenario and captures, console result if needed. | Ticket practice |
| Emulator isolation | Run each PCSX2 instance with its own settings and its own memory card files; never use the owner's main PCSX2 card files. One run at a time per instance; confirm the instance has exited before the next run. | c662, c664 |
| Console runs | Ask the owner first, stop after the first hang or no-response, and expect a power cycle after any run that resets the IOP. Use `keep-iop` to keep the ps2link log. | c681, c706 |
| Review cadence | Review once per two batches; before the prototype only serious findings are fixed. | c662 |
