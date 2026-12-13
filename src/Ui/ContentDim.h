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

        // The cover of a content change: 1 at the change, then it clears to 0. It has the colour of the dim.
        Motion::Tween<1> Cover;
    };

    // Fades the dim in while an overlay is open, and out after it closed. Call it one time for each loop.
    void UpdateContentDim(ContentDim& dim, bool isDimmed);

    // Starts the cover for a new section or a new view of the content area. A second call restarts it.
    void CoverContent(ContentDim& dim);

    // Draw this after the screen and before the menu.
    void DrawContentDim(Gs::DrawList& list, const ContentDim& dim);
}
