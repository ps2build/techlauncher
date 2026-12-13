#pragma once

#include "Core/Types.h"
#include "Platform/Deadline.h"

namespace Gs
{
    // The time that a wait for the VIF1, the GIF or a DMA channel can last. After a stall the limit is shorter.
    inline constexpr u32 STALL_LIMIT_MILLISECONDS = 2000;
    inline constexpr u32 STALL_REPEAT_LIMIT_MILLISECONDS = 100;

    // Logs the registers of the DMA and the GIF, resets the channels, and fills the screen with a colour that no other
    // state uses. `place` names the wait that did not end.
    void ReportStall(const char* place);

    [[nodiscard]] u32 StallLimitMilliseconds();

    // Calls `isDone` until it returns true. Returns false, after `ReportStall`, if the limit passes first.
    template <typename Done>
    [[nodiscard]] bool WaitBounded(const char* const place, const Done isDone)
    {
        const u32 start = Platform::ReadCycleCount();
        const u32 limit = StallLimitMilliseconds();

        while (!isDone())
        {
            if (!Platform::HasElapsed(start, Platform::ReadCycleCount(), limit)) continue;

            ReportStall(place);
            return false;
        }

        return true;
    }
}
