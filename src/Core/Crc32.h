#pragma once

#include "Core/Types.h"

#include <array>
#include <span>

namespace Core
{
    namespace Internal
    {
        constexpr std::array<u32, 256> MakeCrcTable()
        {
            std::array<u32, 256> table = {};

            for (u32 i = 0; i < 256; i++)
            {
                u32 value = i;
                for (u32 bit = 0; bit < 8; bit++)
                {
                    value = (value & 1) != 0 ? (value >> 1) ^ 0xEDB88320u : value >> 1;
                }

                table[i] = value;
            }

            return table;
        }

        inline constexpr std::array<u32, 256> CRC_TABLE = MakeCrcTable();
    }

    // The CRC-32 of the IEEE 802.3 standard. Start with `CRC32_START`, call `UpdateCrc32` for each block, and call
    // `FinishCrc32` at the end.
    inline constexpr u32 CRC32_START = 0xFFFFFFFFu;

    [[nodiscard]] constexpr u32 UpdateCrc32(u32 crc, const std::span<const u8> bytes)
    {
        for (const u8 byte : bytes)
        {
            crc = Internal::CRC_TABLE[(crc ^ byte) & 0xFF] ^ (crc >> 8);
        }

        return crc;
    }

    [[nodiscard]] constexpr u32 FinishCrc32(const u32 crc)
    {
        return ~crc;
    }
}
