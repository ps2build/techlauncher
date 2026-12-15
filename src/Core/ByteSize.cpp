#include "Core/ByteSize.h"

#include <cstdio>

namespace Core
{
    FixedString<16> FormatByteSize(const u64 bytes)
    {
        constexpr u64 KILOBYTE = 1024;
        constexpr u64 MEGABYTE = KILOBYTE * KILOBYTE;
        constexpr u64 GIGABYTE = MEGABYTE * KILOBYTE;

        char text[16];

        if (bytes < KILOBYTE)
        {
            std::snprintf(text, sizeof(text), "%u B", static_cast<unsigned>(bytes));
        }
        else if (bytes < MEGABYTE)
        {
            std::snprintf(text, sizeof(text), "%u KB", static_cast<unsigned>(bytes / KILOBYTE));
        }
        else if (bytes < GIGABYTE)
        {
            const u32 tenths = static_cast<u32>(bytes / (MEGABYTE / 10));
            std::snprintf(text, sizeof(text), "%u.%u MB", static_cast<unsigned>(tenths / 10),
                          static_cast<unsigned>(tenths % 10));
        }
        else
        {
            const u32 tenths = static_cast<u32>(bytes / (GIGABYTE / 10));
            std::snprintf(text, sizeof(text), "%u.%u GB", static_cast<unsigned>(tenths / 10),
                          static_cast<unsigned>(tenths % 10));
        }

        return FixedString<16>(text);
    }
}
