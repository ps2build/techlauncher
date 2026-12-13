#pragma once

#include "Motion/Clock.h"

namespace Motion
{
    // A time span that begins at one moment. It ends after `Fields` fields. A timeline of 0 seconds does not end:
    // it measures the time since it began.
    struct Timeline
    {
        Field Start = 0;
        u32 Fields = 0;
        bool IsBegun = false;
    };

    void Begin(Timeline& timeline, float seconds);

    // Starts a stopwatch: a timeline that measures the time since this call. It does not note motion, because the
    // caller can restart it in each loop.
    void Restart(Timeline& timeline);

    // Puts the timeline back to the state before `Begin`.
    void Stop(Timeline& timeline);

    // True from `Begin` to the end of the span. A running timeline notes that the picture changes in the next field.
    [[nodiscard]] bool IsRunning(const Timeline& timeline);

    // True after the span ended.
    [[nodiscard]] bool IsDone(const Timeline& timeline);

    // The part of the span that has passed, from 0 to 1. The value is 1 for a timeline that did not begin.
    [[nodiscard]] float ProgressOf(const Timeline& timeline);

    // The time since `Begin`, in seconds. The value is 0 for a timeline that did not begin.
    [[nodiscard]] float SecondsOf(const Timeline& timeline);
}
