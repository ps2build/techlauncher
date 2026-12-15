# Decisions of 2026-12-14 and 2026-12-15 and how to reverse them

This file records the decisions about the branches and pull requests of this period. The product decisions are in [plan.md](plan.md). The state of each branch is in [status.md](status.md).

"Agent" in the column "Decided by" means that the owner did not choose or confirm the decision. Review those first.

## Before you reverse a commit

- Revert the commits in the order that the table gives, with `git revert <commit> ...` on the named branch.
- Each command was tested against the branch tips of 2026-12-15 (`160212a`, `f3177cc`, `29f598b`). The test only shows that the revert applies. Build and run the host tests after it.
- Merge the pull requests with a merge commit. A squash or a rebase merge removes the commits from `main`, and the commands in this file then do not work.
- Do not force push and do not delete the branches. They hold the earlier states.

## Branches and pull requests

| ID | Decision | Reason | Decided by | How to reverse |
|---|---|---|---|---|
| B1 | Branches that are ready or nearly ready for a merge have a pull request. | Another person can take over the work. | Owner | `gh pr close <number>`. The branch stays. |
| B2 | The disc retry work is not in PR 1. It is on `ps2-264-disc-retry` with PR 2, a draft. | Its first commit stopped disc reads on the console. | Agent | Merge PR 2 into `ps2-264-disc-mmce`. |
| B3 | PR 2 has the base `ps2-264-disc-mmce`, not `main`. | It needs the commits of PR 1. | Agent | `gh pr edit 2 --base main` after PR 1 is merged. |
| B4 | PR 3 (USB free space) is a draft. | It has no console run, and it conflicts with PR 1 in 5 files. | Agent | `gh pr ready 3` |
| B5 | PR 1 merges before PR 3. This is a proposal, and no pull request is merged. | PR 1 changes the module load order that PR 3 uses. | Agent | Merge PR 3 first and resolve the same 5 files in PR 1. |
| B6 | `ps2-264-icon-culling` has no pull request. | PR 1 contains all its commits. | Agent | `gh pr create --base main --head ps2-264-icon-culling` |
| B7 | `ps2-264-remove-vignette` is pushed and has no pull request. | The owner keeps the vignette. | Owner (vignette), agent (no pull request) | `gh pr create --base main --head ps2-264-remove-vignette`. It conflicts with `main` in `src/Ui/Backdrop.cpp`. |
| B8 | `ps2-264-log-file` is pushed and has no pull request. | D75 in plan.md defers the debug mode. | Owner (D75), agent (no pull request) | `gh pr create --base ps2-264-disc-mmce --head ps2-264-log-file` |
| B9 | `ps2-264-disc-probe-screen` is a test branch and has no pull request. | It shows the disc probe steps in place of the disc title. | Agent | No step is necessary. Do not merge it. |
| B10 | Pull requests have a title and no text. | Rule of the owner. | Owner | Add text with `gh pr edit <number> --body`. |

## Code in PR 1 (`ps2-264-disc-mmce`)

| ID | Decision | Reason | Decided by | How to reverse |
|---|---|---|---|---|
| C1 | The EE worker asks for the MMCE probe. A call that the broker did not send is not counted. | The monitor and the worker must not use the MMCE driver at the same time. | Agent | `git revert 59e2b0f 9e79849`. Revert `59e2b0f` alone to change only the count. |
| C2 | The monitor threads have the priority 48, and the table is written tail first. | The pad thread (46) must run before the monitor, and the EE must not accept a table that is not complete. | Agent | `git revert 7014f07` |
| C3 | Files are read through aligned blocks. Reads from an MMCE are 4 KiB each. The read size comes from the source device. | IOP DMA can damage EE cache lines, and a long MMCE read stops the pad. | Agent | `git revert 46b134c` changes only the source rule and brings the long reads back. To remove all of it, run `git revert 46b134c ca1dadb` and resolve `hosttest/Tests.cpp` by hand. |
| C4 | `Core::RoundToInt` replaces the C library. | Size and speed. | Agent | `git revert cfef1b5 2d8a668` |
| C5 | The disc colours are calculated one time for each row. | Speed. | Agent | `git revert a4a1ded` |
| C6 | A small heap sort replaces `std::sort`. | The unpacked ELF is 37 KB smaller. | Agent | `git revert b57c657` |

## Code in PR 2 (`ps2-264-disc-retry`)

| ID | Decision | Reason | Decided by | How to reverse |
|---|---|---|---|---|
| R1 | Disc mounts and title reads are tried again, and the probe reads the root and `SYSTEM.CNF`. | Disc reads were not consistent on the console. | Agent | Close PR 2, or `git revert 5f54373 3f57980`. |

## Code in PR 3 (`ps2-264-usb-free-space`)

| ID | Decision | Reason | Decided by | How to reverse |
|---|---|---|---|---|
| U1 | The monitor wraps `bdm_connect_fs` and checks each volume at its mount. It never starts a long read. This replaces the first read after 2 s of idle time. | The long read held the driver lock, and a listing or a copy stopped. | Agent | `git revert 29f598b 01224eb 79db719 6e82c7c 5c437b1`. The branch then has the 3 medium defects of `174b541` again. |
| U2 | A FAT32 volume without a valid free count shows no size, and the room check does not refuse a copy to it. | The size needs a scan of the whole FAT. | Agent | Return 1 for these volumes in `monitor_is_free_space_quick` (`iop/monitor/UsbVolume.c`). The long scan then comes back. |
| U3 | An exFAT volume with more than 0x200000 clusters shows no size. | The read time is an estimate (1 to 2 s at 0x400000) and is not measured. | Agent | Change `MONITOR_EXFAT_CLUSTER_LIMIT` in `iop/monitor/UsbVolume.h`. |
| U4 | A logical drive in an extended partition shows no size. | The layout is rare, and no scan starts. | Agent | Follow the partition entries in `inspect_volume` (`iop/monitor/UsbSpace.c`). |
| U5 | USB size requests use the USB broker. | A memory card that does not answer stopped the USB sizes. | Agent | `git revert d24ea03` |

## Deferred work

| ID | Decision | Decided by | How to start it again |
|---|---|---|---|
| W1 | Drive init for a start as a memory card system update is deferred. | Owner | See the disc init gap in [status.md](status.md). |
| W2 | A memory card update release is wanted later. | Owner | See [status.md](status.md). |
| W3 | Console tests wait until the owner says that the link is up. | Owner | Run `techlauncher-pr1-160212a.elf`, then `techlauncher-disc-probe-screen.elf`, from the folder `builds`. |

## Work that is only on the computer of the owner

Nobody decided about these items. They are not changed, not committed and not on GitHub.

| Item | Content |
|---|---|
| `launcher/hosttest/IconRenderTests.cpp` | A test for a nearly closed mesh, 43 lines. PR 1 has a similar test. |
| `scratch/wt/vig_diag`, `scratch/wt/vig_none` | One line of debug code in each. |
| `stash@{0}` | "rig diagnostic stages (uncommitted)" |
