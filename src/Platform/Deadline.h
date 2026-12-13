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

    // Counts the time from its construction. The 32-bit Count wraps after about 14.5 s. The stopwatch extends it to
    // 64 bits if the caller reads it at least once in each 14 s. One thread only uses a stopwatch.
    class Stopwatch
    {
    public:
        Stopwatch() : _lastCount(ReadCycleCount()) {}

        [[nodiscard]] u64 ElapsedMilliseconds() { return ElapsedMillisecondsAt(ReadCycleCount()); }

        // `count` is the Count value of the read.
        [[nodiscard]] u64 ElapsedMillisecondsAt(const u32 count)
        {
            _ticks += static_cast<u32>(count - _lastCount);
            _lastCount = count;

            return _ticks / TICKS_PER_MILLISECOND;
        }

    private:
        u64 _ticks = 0;
        u32 _lastCount = 0;
    };
}
