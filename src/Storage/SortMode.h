#pragma once

#include "Core/Types.h"

namespace Storage
{
    // The order of the entries of a folder in Files. NAME is the default.
    enum class SortMode : u8
    {
        NAME,
        CHANGED,
        SIZE,
        TITLE,
        COUNT,
    };

    // `direction` is -1 for the previous mode and 1 for the next mode. The last mode is followed by the first.
    [[nodiscard]] SortMode StepSortMode(SortMode mode, i32 direction);
}
