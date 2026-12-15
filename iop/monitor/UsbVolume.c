#include "UsbVolume.h"

#define BOOT_SIGNATURE_OFFSET 510u
#define BOOT_SIGNATURE 0xAA55u

#define EXFAT_NAME_OFFSET 3u
#define EXFAT_NAME_BYTES 8u
#define EXFAT_CLUSTERS_OFFSET 92u

#define BYTES_PER_SECTOR_OFFSET 11u
#define SECTORS_PER_CLUSTER_OFFSET 13u
#define RESERVED_SECTORS_OFFSET 14u
#define FAT_COUNT_OFFSET 16u
#define ROOT_ENTRIES_OFFSET 17u
#define TOTAL_SECTORS_16_OFFSET 19u
#define FAT_SECTORS_16_OFFSET 22u
#define TOTAL_SECTORS_32_OFFSET 32u
#define FAT_SECTORS_32_OFFSET 36u
#define INFO_SECTOR_OFFSET 48u

#define ROOT_ENTRIES_PER_SECTOR 16u
#define FAT16_CLUSTER_LIMIT 65525u

#define INFO_LEAD_OFFSET 0u
#define INFO_STRUCT_OFFSET 484u
#define INFO_FREE_OFFSET 488u
#define INFO_TRAIL_OFFSET 508u
#define INFO_LEAD 0x41615252u
#define INFO_STRUCT 0x61417272u
#define INFO_TRAIL 0xAA550000u

static uint32_t read_16(const uint8_t* const bytes)
{
    return (uint32_t)bytes[0] | ((uint32_t)bytes[1] << 8);
}

static uint32_t read_32(const uint8_t* const bytes)
{
    return read_16(bytes) | (read_16(bytes + 2) << 16);
}

static int is_exfat(const uint8_t* const boot)
{
    static const char NAME[EXFAT_NAME_BYTES + 1] = "EXFAT   ";

    for (uint32_t i = 0; i < EXFAT_NAME_BYTES; i++)
    {
        if (boot[EXFAT_NAME_OFFSET + i] != (uint8_t)NAME[i]) return 0;
    }

    return 1;
}

// Returns 0 if the sector is not the boot sector of a FAT volume.
static uint32_t fat_clusters(const uint8_t* const boot)
{
    const uint32_t cluster_sectors = boot[SECTORS_PER_CLUSTER_OFFSET];
    const uint32_t fat_count = boot[FAT_COUNT_OFFSET];
    if (read_16(boot + BYTES_PER_SECTOR_OFFSET) != MONITOR_SECTOR_BYTES) return 0;
    if (cluster_sectors == 0 || (fat_count != 1 && fat_count != 2)) return 0;

    uint32_t total = read_16(boot + TOTAL_SECTORS_16_OFFSET);
    if (total == 0) total = read_32(boot + TOTAL_SECTORS_32_OFFSET);

    uint32_t fat_sectors = read_16(boot + FAT_SECTORS_16_OFFSET);
    if (fat_sectors == 0) fat_sectors = read_32(boot + FAT_SECTORS_32_OFFSET);
    if (fat_sectors > total / fat_count) return 0;

    const uint32_t root_sectors = read_16(boot + ROOT_ENTRIES_OFFSET) / ROOT_ENTRIES_PER_SECTOR;
    const uint32_t before_data = read_16(boot + RESERVED_SECTORS_OFFSET) + root_sectors;
    const uint32_t after_fats = total - fat_sectors * fat_count;

    return after_fats < before_data ? 0 : (after_fats - before_data) / cluster_sectors;
}

static int has_free_count(const uint8_t* const boot, const uint8_t* const info, const uint32_t clusters)
{
    // The driver uses the sector only if it is the sector after the boot sector.
    if (read_16(boot + INFO_SECTOR_OFFSET) != 1) return 0;

    const int is_signed = read_32(info + INFO_LEAD_OFFSET) == INFO_LEAD &&
                          read_32(info + INFO_STRUCT_OFFSET) == INFO_STRUCT &&
                          read_32(info + INFO_TRAIL_OFFSET) == INFO_TRAIL;

    return is_signed && read_32(info + INFO_FREE_OFFSET) <= clusters;
}

int monitor_is_free_space_quick(const uint8_t* const boot, const uint8_t* const info)
{
    if (read_16(boot + BOOT_SIGNATURE_OFFSET) != BOOT_SIGNATURE) return 0;
    if (is_exfat(boot)) return read_32(boot + EXFAT_CLUSTERS_OFFSET) <= MONITOR_EXFAT_CLUSTER_LIMIT;

    const uint32_t clusters = fat_clusters(boot);
    if (clusters == 0) return 0;

    return clusters <= FAT16_CLUSTER_LIMIT || has_free_count(boot, info, clusters);
}
