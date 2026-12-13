#pragma once

#include "Gs/DrawList.h"

namespace Ui
{
    // A bar with a frame of 1 pixel and square corners. The fill goes from the left inside the frame. `percent` is
    // from 0 to 100.
    void DrawProgressBar(Gs::DrawList& list, Gs::Rect rect, u8 percent);
}
