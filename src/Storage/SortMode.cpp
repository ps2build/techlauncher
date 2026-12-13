#include "Storage/SortMode.h"

namespace Storage
{
    SortMode StepSortMode(const SortMode mode, const i32 direction)
    {
        const i32 count = static_cast<i32>(SortMode::COUNT);

        return static_cast<SortMode>((static_cast<i32>(mode) + direction + count) % count);
    }
}
