# Console testing (real PS2 through ps2rig)

How the launcher is run on techwritescode's real PS2. Emulator runs are in [emulator-testing.md](emulator-testing.md).
The console is the final check for anything visual or timing-related; a result seen only in PCSX2 is reported as
"PCSX2 only".

## Setup

| Item | Value |
|---|---|
| Console | Real PS2 running ps2link, at `10.0.10.111` (development PC is `10.0.10.10`) |
| Memory card slot 1 | MMCE card; behaves as an ordinary card with `rom0:MCMAN` (comment 713) |
| Memory card slot 2 | Empty (comments 713, 715) |
| USB | 123 GB SanDisk stick, FAT32 (comment 713) |
| Display, normal | RCA composite cable: only 480i and 576i are visible; 480p, 720p and 1080i give a black screen (comment 708) |
| Display, sometimes | HDMI adapter: all modes visible, 480i, 576i, 480p, 720p, 1080i (comment 709) |
| Rig tool | `D:\_PLATFORMS\PLAYSTATION\PS2DEV\ps2rig\ps2rig.exe` (Go, CC0; source in the same folder) |
| Rig data | `D:\_PLATFORMS\PLAYSTATION\PS2DEV\ps2rig\ps2rig-data\<run-id>\` |

Ask techwritescode which cable is connected before judging a black screen. Every black screen before comment 708 was
the composite cable, not a bug.

## ps2rig

ps2rig runs one ELF on the console through ps2link and returns one JSON result. A service next to the console queues
runs one at a time; the CLI talks to it at `$PS2RIG_URL` (default `http://127.0.0.1:7878`).

Start the service (leave it running in its own terminal):

```
ps2rig.exe serve -H 10.0.10.111
```

The default address is `192.168.0.10` (or `$PS2HOSTNAME`); with the wrong address runs end as `no_result` with empty
output (comment 706). Other `serve` flags: `--data` (run history, default `ps2rig-data`), `--default-timeout`
(seconds, default 30), `--keep` (runs kept, default 200), `--listen` (default `127.0.0.1:7878`), `--reset-wait`
(wait for ps2link after a loader reset, default 5 s). A GUI with the same service is `ps2rig-gui.exe`.

CLI commands:

| Command | Does |
|---|---|
| `ps2rig status` | Queue, current run, last outcome and console address. Run first; "connection refused" means the service is not running |
| `ps2rig run [--timeout N] [--no-reset] <elf> [args...]` | Uploads the ELF, runs it, prints the result JSON. Arguments arrive as `argv[1..]` |
| `ps2rig list` | Recent runs |
| `ps2rig get <run-id>` | Record of one run |
| `ps2rig artifact <run-id> stdout.txt` | Full console output of a run (the result holds only the last 8 KB) |
| `ps2rig cancel <run-id>` | Cancels a run |

`--timeout` is at most 600 seconds; without it the service default applies. `--no-reset` skips the restart of ps2link before the run; the default reset adds about
5 s. The same operations exist as MCP tools (`ps2rig mcp`: `run_elf`, `get_run`, `list_runs`, `get_artifact`,
`cancel_run`, `console_status`) for harnesses that use MCP; the CLI is enough.

Each run gets a folder `ps2rig-data\<run-id>\` with `program.elf`, `stdout.txt` and `result.json`. Run ids look like
`20261213T151631-0210`; cite them in reports.

On the console the program is `host:program.elf`, and `host:` is served from that run folder. So `argv[0]` is
`host:program.elf`, and the launcher's `launcher.cfg` and `input.script` would be looked up in the run folder, which
is new and empty for every run.

### Outcomes

| Outcome | Meaning | For the launcher |
|---|---|---|
| `pass` | Program printed `[ps2rig] exit=0` | Test programs only |
| `fail` | Program printed `[ps2rig] exit=<nonzero>` | Test programs only |
| `crash` | ps2link printed an exception report | A real crash |
| `hang` | Timeout passed with no exit line | Normal for the launcher: it never exits. Read the log and the screen |
| `no_result` | Run ended without an exit line | Normal after a launcher start without `keep-iop`: the IOP reset drops the link |
| `no_response` | Console did not answer | Wrong address, console off, ps2link not running, or the console needs a power cycle. Stop and ask |
| `cancelled` | Cancelled | |

## Power-cycle rule

A normal launcher start resets the IOP. That removes ps2link and the network link, so after the run the console no
longer answers the rig (comments 681, 707). Before every new run techwritescode must power-cycle the console back into
ps2link. ps2rig has no remote power control.

Workflow for one console check:

1. Agree with techwritescode that they are at the console and which cable is connected.
2. `ps2rig status`, then one `ps2rig run`.
3. Ask techwritescode what the screen shows; the screen is the result when the link drops.
4. Ask them to power-cycle into ps2link before the next run. Do not queue a second run.

## Boot arguments for diagnostics

Parsed in `src/Gs/VideoSelect.cpp`, any order after the program name:

| Argument | Effect |
|---|---|
| `480i`, `576i`, `480p`, `720p`, `1080i` | Video mode for this start (last one wins) |
| `keep-iop` | No IOP reset: ps2link stays, the log keeps streaming to the rig. The storage worker does not start, so cards, USB, config and cache are not read. Each boot stage logs `Boot: <stage>` and every 120th frame `Boot: frame N` |
| `storage` | With `keep-iop`: the storage worker and the USB/card drivers start on top of ps2link (comment 713) |

Commands used:

```
ps2rig run --timeout 300 D:\_PLATFORMS\PLAYSTATION\PS2DEV\launcher\build\bin\launcher.elf keep-iop 480i
ps2rig run --timeout 300 D:\_PLATFORMS\PLAYSTATION\PS2DEV\launcher\build\bin\launcher.elf keep-iop storage 480i
ps2rig run D:\_PLATFORMS\PLAYSTATION\PS2DEV\launcher\build\bin\launcher.elf 480i
```

| Point | Detail |
|---|---|
| Use the unpacked ELF | `build/bin/launcher.elf`. The packed ELF (`launcher-packed.elf`, ps2pack stub) hangs on the console after loading, while it boots in PCSX2 (comment 731, open) |
| `host:` lives only during the run | The rig serves `host:` only while the run timer runs; after the timeout Host shows "not readable". Use a long `--timeout` when Host matters (comment 715) |
| Plain `keep-iop` is not a storage test | "Boot device ready not reached" and "The config file was not read in time" under plain `keep-iop` come from the worker not starting (comment 713), not from a bug |
| Visual checks on composite | Use `480i` (or `576i` on PAL) unless the HDMI adapter is connected |

Results from these runs so far: first picture with `keep-iop 480i` (comment 708); all modes over HDMI, boot timing gs
ready 3 ms, first frame 218 ms, input ready 253 ms (comment 711); storage on hardware with `keep-iop storage` (comment
713); empty slot 2 shown as "empty" (comment 715).

## Risky module loads

Loading USB IRX modules (usbd, bdm, bdmfs_fatfs, usbmass_bd) under ps2link once hung the console before the first
module returned, in a test program on 2026-10-11 (another project). The launcher's own `keep-iop storage` start loaded
them without a hang (comment 713). Rules:

| Rule |
|---|
| Try any new module-loading sequence in PCSX2 first |
| Run it on the console only when techwritescode is ready to power-cycle |
| After the first `no_response`, stop; do not retry |
| `rom0:` memory card modules (SIO2MAN, MCMAN, MCSERV) are safe |

## Test programs on the console

A small separate program (for example to read files off the console's card) must:

| Rule | Why |
|---|---|
| Print `[ps2rig] exit=<code>` as its last line | Ends the run as `pass`/`fail`; without it the run waits for the timeout and reports `hang` |
| Call `SleepThread()` after that line, never return from `main` | Returning from `main` reboots the console |
| Not reset the IOP if its output is needed | The reset drops the rig link; use the screen (`scr_printf`) instead if a reset is required |
| Print data as text | Output reaches the PC only as `stdout.txt` |

Example: `tools/icondump/` (from `scratch\mcdump`, comment 730). It loads `rom0:SIO2MAN` and `rom0:MCMAN`, reads four
fixed files from `mc0:` and prints each as `DUMP <path> size N`, `B64 <base64>` lines and `DUMP <path> end`, then the
exit line and `SleepThread()`.

| File | Use |
|---|---|
| `ps2.yaml`, `src/main.c` | Build with `ps2build build` in that folder; edit the paths in `main()` for other files |
| `decode_dump.py <stdout.txt> <dir>` | Writes each dumped file as `<folder>__<name>` (for example `BOOT__BOOT.icn`) |
| `icn.py <file.icn>` | Prints the header (shapes, vertex count, frames), position, UV and colour ranges |
| `tex.py <file.icn>` | Decodes the RLE texture to `<name>_tex.png` (128x128) |
| `render.py` | Flat software render of the icon to PNG; the input and output paths are fixed in the last lines (`files/...`) |

Get the log with `ps2rig artifact <run-id> stdout.txt > stdout.txt`. Dumped files are the owner's data: keep them in a
scratch folder, never in git.

## Evidence a console check produces

| Evidence | Source |
|---|---|
| Run id, outcome, timings | `ps2rig run` JSON, `result.json` |
| Console log | `stdout.txt` (full) via `ps2rig artifact` |
| Screen result | techwritescode's description or photo |
| ELF identity | Commit and SHA-256 of the ELF sent (the result has `elf_sha256`) |

A report states the commit, the arguments, the cable, the run id, what the log and the screen showed, and what was not
covered.
