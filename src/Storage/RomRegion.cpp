#include "Storage/RomRegion.h"

namespace Storage
{
    namespace
    {
        // The text starts with 4 version digits. The region letter is the 5th character.
        constexpr usize REGION_INDEX = 4;

        // One byte, written by the worker and read by the frame thread.
        volatile RomRegion published = RomRegion::UNKNOWN;
        volatile bool isPublished = false;
    }

    RomRegion ParseRomRegion(const std::string_view romVersion)
    {
        if (romVersion.size() <= REGION_INDEX) return RomRegion::UNKNOWN;

        const char letter = romVersion[REGION_INDEX];
        if (letter == 'J') return RomRegion::JAPAN;
        if (letter == 'E') return RomRegion::EUROPE;

        const bool isLetter = letter >= 'A' && letter <= 'Z';
        return isLetter ? RomRegion::OTHER : RomRegion::UNKNOWN;
    }

    void PublishRomRegion(const RomRegion region)
    {
        published = region;
        isPublished = true;
    }

    bool IsRomRegionPublished()
    {
        return isPublished;
    }

    RomRegion PublishedRomRegion()
    {
        return published;
    }
}
