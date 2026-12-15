#pragma once

#include <stdint.h>

#define MONITOR_SECTOR_BYTES 512u

// The free space of an exFAT volume comes from a bitmap with one bit per cluster. A volume with more clusters than this
// limit has a bitmap of more than 512 KiB.
#define MONITOR_EXFAT_CLUSTER_LIMIT 0x400000u

// `boot` is the first sector of the volume and `info` is the sector after it. Returns 1 if the file system driver can
// tell the free space without a long read: a FAT32 volume must have a valid free count in `info`, because the driver
// scans the whole FAT without it. Returns 0 for a volume that the function does not know.
int monitor_is_free_space_quick(const uint8_t* boot, const uint8_t* info);
