#pragma once

#include "Gs/DrawList.h"

namespace Ui
{
    // The box of a stepper arrow is 10 pixels wide and 10 pixels tall. The triangle fills the half of the box that is
    // next to the value: 5 pixels wide.
    inline constexpr i32 STEPPER_ARROW_SIZE = 10;

    enum class ArrowSide : u8
    {
        // Points left. It steps to the previous value.
        LEFT,

        // Points right. It steps to the next value.
        RIGHT,
    };

    // `x` is the left edge of the box. `centreY` is the middle of the box. Returns the width of the box.
    i32 DrawStepperArrow(Gs::DrawList& list, i32 x, i32 centreY, ArrowSide side, Gs::Color color);
}
