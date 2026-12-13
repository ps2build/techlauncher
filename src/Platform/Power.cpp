#include "Platform/Power.h"

#include "Core/Types.h"

#include <libcdvd.h>

namespace Platform
{
    bool PowerOffConsole()
    {
        u32 result = 0;

        return sceCdPowerOff(&result) != 0;
    }
} // namespace Platform
