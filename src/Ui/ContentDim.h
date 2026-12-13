#pragma once

#include "Gs/DrawList.h"
#include "Motion/Tween.h"

namespace Ui
{
    // The dark layer over the area between the metal bands. The bands are not under it, thus they stay lit.
    struct ContentDim
    {
        // The dim of an overlay: 0 for no dim, 1 for the full dim.
        Motion::Tween<1> Opacity;
    };

    // Fades the dim in while an overlay is open, and out after it closed. Call it one time for each loop.
    void UpdateContentDim(ContentDim& dim, bool isDimmed);

    // Draw this after the screen and before the menu.
    void DrawContentDim(Gs::DrawList& list, const ContentDim& dim);
}
