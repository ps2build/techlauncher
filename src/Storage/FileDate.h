#pragma once

#include "Core/Types.h"

namespace Storage
{
    // A calendar date and a time of day, without a time zone. The year 0 shows that there is no date.
    struct Stamp
    {
        u16 Year = 0;
        u8 Month = 0;
        u8 Day = 0;
        u8 Hour = 0;
        u8 Minute = 0;
    };

    // The memory card stores the time of the console clock. The clock runs in Japan time.
    inline constexpr i32 CARD_CLOCK_MINUTES_FROM_UTC = 540;

    // A valid stamp has a year from 1900 to 2999 and a day that the month has in that year.
    [[nodiscard]] bool IsValidStamp(const Stamp& stamp);

    // Reads the 8-byte time field of an I/O stat: byte 1 is the second, byte 2 the minute, byte 3 the hour, byte 4 the
    // day, byte 5 the month, bytes 6 and 7 the year. A year below 200 is the number of years after 1900, as the PCSX2
    // host device gives it. Returns a stamp with the year 0 if the field is not a valid date.
    [[nodiscard]] Stamp ReadStamp(const u8 (&field)[8]);

    // Returns the stamp that is `minutes` later. A negative value gives an earlier stamp. A stamp that is not valid
    // does not change.
    [[nodiscard]] Stamp AddMinutes(const Stamp& stamp, i32 minutes);
}
