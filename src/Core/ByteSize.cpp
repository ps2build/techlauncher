#include "Core/ByteSize.h"

#include <cstdio>

namespace Core
{
    FixedString<16> FormatByteSize(const u32 bytes)
    {
        constexpr u32 KILOBYTE = 1024;
        constexpr u32 MEGABYTE = KILOBYTE * KILOBYTE;

        char text[16];

        if (bytes < KILOBYTE)
        {
            std::snprintf(text, sizeof(text), "%u B", static_cast<unsigned>(bytes));
        }
        else if (bytes < MEGABYTE)
        {
            std::snprintf(text, sizeof(text), "%u KB", static_cast<unsigned>(bytes / KILOBYTE));
        }
        else
        {
            const u32 tenths = bytes / (MEGABYTE / 10);
            std::snprintf(text, sizeof(text), "%u.%u MB", static_cast<unsigned>(tenths / 10),
                          static_cast<unsigned>(tenths % 10));
        }

        return FixedString<16>(text);
    }
}
