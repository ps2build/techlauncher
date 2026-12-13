#pragma once

#include "Gs/DrawList.h"

namespace Ui
{
    inline constexpr i32 SWATCH_SIZE = 16;

    // The space between two swatches in a row.
    inline constexpr i32 SWATCH_GAP = 10;

    // A square of one colour. The selected swatch has a ring of 2 pixels that is 2 pixels away from the square. The
    // ring stays outside the box of `SWATCH_SIZE`. `x` is the left edge of the square. Returns the width.
    i32 DrawSwatch(Gs::DrawList& list, i32 x, i32 centreY, Gs::Color color, bool isSelected);
}
