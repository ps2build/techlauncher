#pragma once

#include "Gs/DrawList.h"
#include "Platform/Clock.h"

namespace Ui
{
    // Draws the time as "HH:MM" with its right edge at `right`. Each digit has the same width, thus the text does not
    // move when the digits change. Draws nothing if the time is not valid. `centreY` is the middle of the text line.
    void DrawClockLabel(Gs::DrawList& list, const Gs::LoadedFont& font, i32 right, i32 centreY,
                        const Platform::TimeOfDay& time, Gs::Color color);
}
