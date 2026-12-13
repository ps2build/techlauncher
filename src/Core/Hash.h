#pragma once

#include "Core/Types.h"

#include <string_view>

namespace Core
{
    // The 32-bit FNV-1a hash of the text. The case of an ASCII letter makes no difference.
    [[nodiscard]] constexpr u32 HashFnv1aLowerCase(const std::string_view text)
    {
        constexpr u32 OFFSET_BASIS = 2166136261u;
        constexpr u32 PRIME = 16777619u;

        u32 hash = OFFSET_BASIS;
        for (const char character : text)
        {
            const bool isUpper = character >= 'A' && character <= 'Z';
            const u32 byte = static_cast<u8>(isUpper ? character + ('a' - 'A') : character);

            hash = (hash ^ byte) * PRIME;
        }

        return hash;
    }
}
