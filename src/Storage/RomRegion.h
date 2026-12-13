#pragma once

#include "Core/Types.h"

#include <string_view>

namespace Storage
{
    enum class RomRegion : u8
    {
        UNKNOWN,
        JAPAN,
        EUROPE,
        OTHER,
    };

    // The region letter of the text in "rom0:ROMVER": the version digits come first, and the letter is the character
    // after them. `EUROPE` is the letter E. `OTHER` is any other letter. Returns `UNKNOWN` if the text is too short or has no letter there.
    [[nodiscard]] RomRegion ParseRomRegion(std::string_view romVersion);

    // The worker thread calls this function.
    void PublishRomRegion(RomRegion region);

    // The frame thread calls this function. The value is `UNKNOWN` until the worker has published the region.
    [[nodiscard]] RomRegion PublishedRomRegion();

    // True after the worker has tried to read the region, also if the read failed. The shell waits for it before it
    // accepts input, because the region sets the confirm button.
    [[nodiscard]] bool IsRomRegionPublished();
}
