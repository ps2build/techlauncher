#pragma once

#include "Core/Types.h"

#include <algorithm>
#include <span>

namespace Core
{
    // Moves the item at `from` to `to`. The items between the two places move by one place. Both places must be less
    // than the size of `items`.
    template <typename T> void MoveItem(const std::span<T> items, const usize from, const usize to)
    {
        if (from < to)
        {
            std::rotate(items.begin() + from, items.begin() + from + 1, items.begin() + to + 1);
            return;
        }

        std::rotate(items.begin() + to, items.begin() + from, items.begin() + from + 1);
    }
}
