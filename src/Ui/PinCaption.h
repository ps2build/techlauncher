#pragma once

#include "Gs/DrawList.h"
#include "Ui/Fonts.h"
#include "Ui/PinCarousel.h"

namespace Ui
{
    // The name pane with its light sweep, the device and size line, and the row of ticks under the row of cubes.
    // `focus` is the focused pin. `activeFrames` is the number of frames that the focused pin has been the focus.
    // `order` tells which pin each place shows. `frame` is the frame counter of the program.
    void DrawPinCaption(Gs::DrawList& list, const PinCarousel& carousel, i32 focus, const PinReorder& order,
                        i32 activeFrames, u32 frame, const Fonts& fonts);
}
