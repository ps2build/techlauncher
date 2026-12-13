#pragma once

#include "Gs/DrawList.h"

namespace Ui
{
    // The light of the Home screen: the glow at the horizon, the dark floor, the two swaying light shafts, the horizon
    // line and the rising dots. Draw this after the ground and before the metal bands. `frame` is the frame counter of
    // the program.
    void DrawHomeScene(Gs::DrawList& list, u32 frame);
}
