#pragma once

#include "Gs/DrawList.h"

namespace Ui
{
    // The width and height of the square, with its frame.
    inline constexpr i32 PULSE_SQUARE_SIZE = 9;

    // The opacity of the square after `frame` frames: 1 to 0.3 to 1 in 1.6 seconds, with ease-in-out on each half.
    [[nodiscard]] float PulseOpacity(u32 frame);

    // A square outline that fades in and out. The box of the square has its left edge at `x`. `frame` is the frame
    // counter of the program. Returns the width.
    i32 DrawPulseSquare(Gs::DrawList& list, i32 x, i32 centreY, u32 frame, Gs::Color color);
}
