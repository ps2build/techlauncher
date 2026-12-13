#include "Ui/StripFit.h"

namespace Ui
{
    usize CountFittingItems(const std::span<const i32> widths, const i32 gap, const i32 available)
    {
        i32 used = 0;

        for (usize i = 0; i < widths.size(); i++)
        {
            used += widths[i] + (i == 0 ? 0 : gap);
            if (used > available) return i;
        }

        return widths.size();
    }
}
