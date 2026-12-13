#include "Ui/PinReorder.h"

#include <algorithm>

namespace Ui
{
    void PickUp(PinReorder& reorder, const i32 index)
    {
        reorder.IsHeld = true;
        reorder.Origin = index;
        reorder.Target = index;
    }

    void MoveHeld(PinReorder& reorder, const i32 target, const i32 count)
    {
        if (!reorder.IsHeld) return;

        reorder.Target = std::clamp(target, 0, std::max(0, count - 1));
    }

    void Release(PinReorder& reorder)
    {
        reorder = PinReorder();
    }

    i32 ShownIndex(const PinReorder& reorder, const i32 slot)
    {
        if (!reorder.IsHeld) return slot;
        if (slot == reorder.Target) return reorder.Origin;

        const bool isShiftedDown = reorder.Origin < reorder.Target && slot >= reorder.Origin && slot < reorder.Target;
        const bool isShiftedUp = reorder.Target < reorder.Origin && slot > reorder.Target && slot <= reorder.Origin;

        if (isShiftedDown) return slot + 1;

        return isShiftedUp ? slot - 1 : slot;
    }

    bool IsMoved(const PinReorder& reorder)
    {
        return reorder.IsHeld && reorder.Origin != reorder.Target;
    }
}
