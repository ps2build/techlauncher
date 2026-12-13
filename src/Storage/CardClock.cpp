#include "Storage/CardClock.h"

#include "Platform/Clock.h"
#include "Storage/FileDate.h"

namespace Storage
{
    i32 CardClockShiftMinutes()
    {
        return Platform::LocalUtcOffsetMinutes() - CARD_CLOCK_MINUTES_FROM_UTC;
    }
}
