#pragma once

#include "Core/Types.h"
#include "Platform/BootTimeline.h"

namespace Platform
{
    // The COP0 Count register of the EE. It wraps after about 14.5 s, thus a deadline must be shorter than 14 s.
    [[nodiscard]] u32 ReadCycleCount();

    // True if `milliseconds` have passed from the Count value `start` to the Count value `now`.
    [[nodiscard]] constexpr bool HasElapsed(const u32 start, const u32 now, const u32 milliseconds)
    {
        return static_cast<u32>(now - start) >= milliseconds * TICKS_PER_MILLISECOND;
    }
}
