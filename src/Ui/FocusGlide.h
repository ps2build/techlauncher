#pragma once

#include "Gs/DrawList.h"
#include "Motion/Tween.h"

namespace Ui
{
    // The pane of the focused row. It glides from the row that had the focus to the new row.
    struct FocusGlide
    {
        // The x position, the y position, the width and the height of the pane.
        Motion::Tween<4> Rect;

        // False until the first call of `MoveFocusPane` or `ReplaceFocusPane`.
        bool IsPlaced = false;
    };

    // Moves the pane to `target`. The first call puts the pane on `target` at once.
    void MoveFocusPane(FocusGlide& glide, Gs::Rect target);

    // Puts the pane on `target` at once. Use it if the rows change, because then the pane has no row to leave.
    void ReplaceFocusPane(FocusGlide& glide, Gs::Rect target);

    [[nodiscard]] Gs::Rect PaneOf(const FocusGlide& glide);
}
