#pragma once

#include "Core/Types.h"

namespace Gs
{
    // The VIF codes and the DMA tags that the frame chain uses. A VIF code is 32 bits: the command in bits 24 to 30,
    // the count in bits 16 to 23 and the immediate value in bits 0 to 15.
    namespace Vif
    {
        inline constexpr u32 NOP = 0x00000000;
        inline constexpr u32 FLUSH = 0x11000000;

        // Sends `count` quadwords to the GIF on PATH2. The data starts at the next quadword.
        [[nodiscard]] constexpr u32 Direct(const u32 count) { return 0x50000000 | (count & 0xFFFF); }
    }

    namespace DmaTag
    {
        inline constexpr u64 CNT = 1;
        inline constexpr u64 END = 7;

        // The `count` quadwords after the tag are the data, and the next tag follows them.
        [[nodiscard]] constexpr u64 Cnt(const u32 count) { return (CNT << 28) | count; }

        // The `count` quadwords after the tag are the data, and the transfer stops after them.
        [[nodiscard]] constexpr u64 End(const u32 count) { return (END << 28) | count; }
    }
}
