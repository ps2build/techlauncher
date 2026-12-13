#include "Storage/AppCacheSignature.h"

#include "Core/Crc32.h"

#include <iterator>

namespace Storage
{
    namespace
    {
        u32 CrcOfNumbers(const u32 crc, const u32 (&numbers)[7])
        {
            u8 bytes[sizeof(numbers)];

            for (usize i = 0; i < std::size(numbers); i++)
            {
                for (usize byte = 0; byte < 4; byte++)
                {
                    bytes[i * 4 + byte] = static_cast<u8>(numbers[i] >> (byte * 8));
                }
            }

            return Core::UpdateCrc32(crc, bytes);
        }
    }

    u32 ContentSignatureOf(const CacheImage& image)
    {
        u32 crc = Core::CRC32_START;

        for (usize i = 0; i < image.Count; i++)
        {
            const CacheVolume& volume = image.Volumes[i];
            const VolumeIdentity& identity = volume.Identity;

            const u32 numbers[7] = {static_cast<u32>(identity.Kind), identity.Port,        identity.Serial,
                                    identity.Sectors,                identity.Fingerprint, ContentCrcOf(volume.Apps),
                                    static_cast<u32>(volume.Apps.Count())};
            crc = CrcOfNumbers(crc, numbers);
        }

        return Core::FinishCrc32(crc);
    }
}
