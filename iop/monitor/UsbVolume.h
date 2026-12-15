#pragma once

#include <stdint.h>

#define MONITOR_SECTOR_BYTES 512u

// The free space of an exFAT volume comes from a bitmap with one bit per cluster. A volume with more clusters than this
// limit has a bitmap of more than 256 KiB. A volume of 256 GiB with clusters of 128 KiB is at the limit.
// TODO: Measure the read time at the limit on a console.
#define MONITOR_EXFAT_CLUSTER_LIMIT 0x200000u

// `boot` is the first sector of the volume and `info` is the sector after it. Returns 1 if the file system driver can
// tell the free space without a long read: a FAT32 volume must have a valid free count in `info`, because the driver
// scans the whole FAT without it. Returns 0 for a volume that the function does not know, also for
// a logical drive in an extended partition.
int monitor_is_free_space_quick(const uint8_t* boot, const uint8_t* info);
