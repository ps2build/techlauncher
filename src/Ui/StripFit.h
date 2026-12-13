#pragma once

#include "Core/Types.h"

#include <span>

namespace Ui
{
    // The number of leading items that fit in `available` pixels. `widths` are the widths of the items, and `gap` is
    // the space between two items. The count is 0 if the first item does not fit.
    [[nodiscard]] usize CountFittingItems(std::span<const i32> widths, i32 gap, i32 available);
}
