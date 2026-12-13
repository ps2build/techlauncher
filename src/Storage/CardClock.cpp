#include "Storage/CardClock.h"

#include "Storage/FileDate.h"

#include <osd_config.h>

namespace Storage
{
    i32 CardClockShiftMinutes()
    {
        const i32 daylightMinutes = configIsDaylightSavingEnabled() != 0 ? 60 : 0;

        return configGetTimezone() - CARD_CLOCK_MINUTES_FROM_UTC + daylightMinutes;
    }
}
