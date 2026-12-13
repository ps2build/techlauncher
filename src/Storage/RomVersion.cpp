#include "Storage/RomVersion.h"

#include "Core/Log.h"
#include "Storage/RomRegion.h"
#include "Storage/TextFile.h"

namespace Storage
{
    namespace
    {
        constexpr const char* ROM_VERSION_PATH = "rom0:ROMVER";
        constexpr usize ROM_VERSION_CAPACITY = 32;
    }

    void ReadRomRegion()
    {
        if (IsRomRegionPublished()) return;

        char buffer[ROM_VERSION_CAPACITY + 1];
        usize size = 0;
        i32 error = 0;

        if (ReadTextFile(ROM_VERSION_PATH, buffer, ROM_VERSION_CAPACITY, size, error) != ReadResult::OK)
        {
            Core::Log("RomRegion: Cannot read %s (%d)", ROM_VERSION_PATH, static_cast<int>(error));
            PublishRomRegion(RomRegion::UNKNOWN);
            return;
        }

        PublishRomRegion(ParseRomRegion({buffer, size}));
        Core::Log("RomRegion: %u", static_cast<unsigned>(PublishedRomRegion()));
    }
}
