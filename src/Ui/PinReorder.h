#pragma once

#include "Core/Types.h"

namespace Ui
{
    // A pin that the user holds to move it in the row of Home. The list of pins does not change while the pin is held:
    // `ShownIndex` gives the pin to show in each place.
    struct PinReorder
    {
        bool IsHeld = false;

        // The place of the held pin in the list, and the place that it has now in the row.
        i32 Origin = 0;
        i32 Target = 0;
    };

    void PickUp(PinReorder& reorder, i32 index);

    // Moves the held pin to `target`, limited to the places from 0 to `count` - 1.
    void MoveHeld(PinReorder& reorder, i32 target, i32 count);

    void Release(PinReorder& reorder);

    // The index in the list of the pin to show in the place `slot`.
    [[nodiscard]] i32 ShownIndex(const PinReorder& reorder, i32 slot);

    // True if the held pin is not in its first place.
    [[nodiscard]] bool IsMoved(const PinReorder& reorder);
}
