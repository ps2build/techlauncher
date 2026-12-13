#pragma once

#include "Core/Types.h"

namespace Storage
{
    // The minutes to add to the time of a memory card entry to get the local time of the console. The console applies
    // its time zone and its daylight saving setting.
    [[nodiscard]] i32 CardClockShiftMinutes();
}
