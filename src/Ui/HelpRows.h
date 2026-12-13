#pragma once

#include "Core/Types.h"

#include <string_view>

namespace Ui
{
    enum class HelpPage : u8
    {
        HOME,
        APPS,
        FILES,
        SETTINGS,

        // A screen that has no rows of its own.
        OTHER,
    };

    struct HelpRow
    {
        std::string_view Keys;
        std::string_view Action;
    };

    inline constexpr usize MAX_HELP_ROWS = 12;

    // Fills `rows` with the controls of the screen, and then the controls of all screens. Returns the number of rows.
    [[nodiscard]] usize HelpRowsOf(HelpPage page, HelpRow (&rows)[MAX_HELP_ROWS]);
}
