#pragma once

#include "Core/Types.h"

namespace Platform
{
    // The local time of the console in the 24-hour format. The time zone and the daylight saving setting of the console
    // are applied.
    struct TimeOfDay
    {
        // False if the clock of the console did not give a time that can be trusted.
        bool IsValid = false;
        u8 Hour = 0;
        u8 Minute = 0;
    };

    // The minutes to add to UTC to get the local time of the console. The time zone and the daylight saving setting of
    // the console are applied. Any thread can call this function.
    [[nodiscard]] i32 LocalUtcOffsetMinutes();

    // The worker thread calls this function before it reads the clock. It starts the CD/DVD library, which waits for the
    // drive. Call it after the IOP reset. Calling it again does nothing.
    void StartClock();

    // The worker thread calls this function. It reads the clock of the console and publishes the time.
    void ReadClock();

    // The frame thread calls this function. It does not wait for the worker.
    [[nodiscard]] TimeOfDay CurrentTime();
}
