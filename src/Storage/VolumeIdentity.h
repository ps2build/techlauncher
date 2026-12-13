#pragma once

#include "Core/Types.h"

#include <string_view>

namespace Storage
{
    enum class VolumeKind : u8
    {
        UNKNOWN,
        MEMORY_CARD,

        // A FAT or exFAT volume that the block device driver mounts, for example a USB drive.
        FAT,
    };

    // The key of a cache block. A volume that moves to another port keeps its key.
    struct VolumeIdentity
    {
        VolumeKind Kind = VolumeKind::UNKNOWN;

        // The memory card port. The value has no meaning for another kind.
        u8 Port = 0;

        // The volume serial number and the number of sectors of the partition. The value 0 shows that the reader did
        // not get them.
        u32 Serial = 0;
        u32 Sectors = 0;

        // The hash of the root listing, from `RootFingerprint`.
        u32 Fingerprint = 0;
    };

    // True if both keys name the same volume. A memory card needs the same port, size and fingerprint. A FAT volume
    // needs the same serial number and sector count. If one key has no serial number, the fingerprints decide.
    [[nodiscard]] bool IsSameVolume(const VolumeIdentity& left, const VolumeIdentity& right);

    // The hash of the names, sizes and dates in a root directory. The order of the entries makes no difference, and the
    // case of a letter in a name makes no difference.
    class RootFingerprint
    {
    public:
        void Add(std::string_view name, u32 size, u32 modified);

        [[nodiscard]] u32 Value() const;

    private:
        u32 _sum = 0;
        u32 _count = 0;
    };
}
