#include "Storage/FileDate.h"

namespace Storage
{
    namespace
    {
        constexpr u32 FIRST_ABSOLUTE_YEAR = 200;
        constexpr u32 YEAR_BASE = 1900;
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
}
