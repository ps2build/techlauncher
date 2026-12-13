#include "Gs/ConsoleStandard.h"

#include <rom0_info.h>

namespace Gs
{
    namespace
    {
        // The name of the ROM has 4 digits. The 5th character is the region letter, E for Europe.
        constexpr int REGION_INDEX = 4;
        constexpr char EUROPE = 'E';
    }

    bool IsPalConsole()
    {
        char romName[14] = {};

        GetRomName(romName);
        return romName[REGION_INDEX] == EUROPE;
    }
}
