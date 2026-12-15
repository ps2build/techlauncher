# Disc probe screen

Test build only. Do not merge this branch. The title of the disc on Home shows the last steps of the disc probe, for example `S8 T12 R2 L3 C54 E00`.

| Field | Meaning |
|---|---|
| `S` | Step: 1 type not steady, 2 type in detection, 3 no readable disc, 4 wait for the next round of attempts, 5 drive not ready, 6 probe runs, 7 probe failed, 8 disc open |
| `T` | `sceCdGetDiskType`, hexadecimal |
| `R` | Last result of `sceCdDiskReady(1)`: 2 ready, 6 not ready, 0 not called |
| `L` | Entries that the probe read in the disc root, -1 if the root did not open |
| `C` | Bytes read from SYSTEM.CNF, -1 if the file did not open, -9 if the probe did not get to it |
| `E` | `sceCdGetError`, hexadecimal |
