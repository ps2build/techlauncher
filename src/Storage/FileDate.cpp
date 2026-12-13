#include "Storage/FileDate.h"

namespace Storage
{
    namespace
    {
        constexpr i32 MINUTES_PER_DAY = 24 * 60;
        constexpr i32 MINUTES_PER_HOUR = 60;
        constexpr u32 FIRST_ABSOLUTE_YEAR = 200;
        constexpr u32 YEAR_BASE = 1900;

        // Days from 1970-01-01 in the proleptic Gregorian calendar. The year starts in March.
        i32 DaysFromDate(const i32 year, const i32 month, const i32 day)
        {
            const i32 shifted = month <= 2 ? year - 1 : year;
            const i32 era = (shifted >= 0 ? shifted : shifted - 399) / 400;
            const i32 yearOfEra = shifted - era * 400;
            const i32 dayOfYear = (153 * (month + (month > 2 ? -3 : 9)) + 2) / 5 + day - 1;
            const i32 dayOfEra = yearOfEra * 365 + yearOfEra / 4 - yearOfEra / 100 + dayOfYear;

            return era * 146097 + dayOfEra - 719468;
        }

        void DateFromDays(const i32 days, i32& year, i32& month, i32& day)
        {
            const i32 shifted = days + 719468;
            const i32 era = (shifted >= 0 ? shifted : shifted - 146096) / 146097;
            const i32 dayOfEra = shifted - era * 146097;
            const i32 yearOfEra = (dayOfEra - dayOfEra / 1460 + dayOfEra / 36524 - dayOfEra / 146096) / 365;
            const i32 dayOfYear = dayOfEra - (365 * yearOfEra + yearOfEra / 4 - yearOfEra / 100);
            const i32 monthIndex = (5 * dayOfYear + 2) / 153;

            day = dayOfYear - (153 * monthIndex + 2) / 5 + 1;
            month = monthIndex < 10 ? monthIndex + 3 : monthIndex - 9;
            year = yearOfEra + era * 400 + (month <= 2 ? 1 : 0);
        }
    }

    bool IsValidStamp(const Stamp& stamp)
    {
        return stamp.Year != 0 && stamp.Month >= 1 && stamp.Month <= 12 && stamp.Day >= 1 && stamp.Day <= 31 &&
               stamp.Hour < 24 && stamp.Minute < 60;
    }

    Stamp ReadStamp(const u8 (&field)[8])
    {
        u32 year = static_cast<u32>(field[6]) | (static_cast<u32>(field[7]) << 8);
        if (year != 0 && year < FIRST_ABSOLUTE_YEAR) year += YEAR_BASE;

        Stamp stamp;
        stamp.Year = static_cast<u16>(year);
        stamp.Month = field[5];
        stamp.Day = field[4];
        stamp.Hour = field[3];
        stamp.Minute = field[2];

        return IsValidStamp(stamp) ? stamp : Stamp();
    }

    Stamp AddMinutes(const Stamp& stamp, const i32 minutes)
    {
        if (!IsValidStamp(stamp)) return stamp;

        const i32 days = DaysFromDate(stamp.Year, stamp.Month, stamp.Day);
        const i32 total = days * MINUTES_PER_DAY + stamp.Hour * MINUTES_PER_HOUR + stamp.Minute + minutes;
        const i32 newDays = (total >= 0 ? total : total - (MINUTES_PER_DAY - 1)) / MINUTES_PER_DAY;
        const i32 minuteOfDay = total - newDays * MINUTES_PER_DAY;

        i32 year = 0;
        i32 month = 0;
        i32 day = 0;
        DateFromDays(newDays, year, month, day);

        Stamp result;
        result.Year = static_cast<u16>(year);
        result.Month = static_cast<u8>(month);
        result.Day = static_cast<u8>(day);
        result.Hour = static_cast<u8>(minuteOfDay / MINUTES_PER_HOUR);
        result.Minute = static_cast<u8>(minuteOfDay % MINUTES_PER_HOUR);
        return result;
    }
}
