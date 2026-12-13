#pragma once

namespace Gs
{
    // True if the ROM of the console is for a PAL region. Does not block.
    [[nodiscard]] bool IsPalConsole();
}
