#include "Storage/VolumeIdentity.h"

#include "Core/Hash.h"

namespace Storage
{
    namespace
    {
        constexpr u32 PRIME = 16777619u;

        u32 Mix(const u32 hash, const u32 value)
        {
            u32 result = hash;
            for (u32 shift = 0; shift < 32; shift += 8) result = (result ^ ((value >> shift) & 0xFF)) * PRIME;

            return result;
        }

        bool HasSerial(const VolumeIdentity& identity)
        {
            return identity.Serial != 0;
        }
    }

    bool IsSameVolume(const VolumeIdentity& left, const VolumeIdentity& right)
    {
        if (left.Kind == VolumeKind::UNKNOWN || left.Kind != right.Kind) return false;

        if (left.Kind == VolumeKind::MEMORY_CARD)
        {
            return left.Port == right.Port && left.Sectors == right.Sectors && left.Fingerprint == right.Fingerprint;
        }

        if (HasSerial(left) && HasSerial(right)) return left.Serial == right.Serial && left.Sectors == right.Sectors;

        return left.Fingerprint == right.Fingerprint;
    }

    void RootFingerprint::Add(const std::string_view name, const u32 size, const u32 modified)
    {
        u32 hash = Core::HashFnv1aLowerCase(name);
        hash = Mix(hash, size);
        hash = Mix(hash, modified);

        _sum += hash;
        _count++;
    }

    u32 RootFingerprint::Value() const
    {
        return Mix(_sum, _count);
    }
}
