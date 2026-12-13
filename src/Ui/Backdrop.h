#pragma once

#include "Gs/DrawList.h"

namespace Ui
{
    // Computes the ground and the two metal bands, and copies them to VRAM. Call this one time, before the first draw.
    void LoadBackdrop();

    // Computes the chrome again with the colours in use and copies it to the VRAM of the images that `LoadBackdrop`
    // made. Does nothing if `LoadBackdrop` did not make the images. The call takes a part of a second.
    void ReloadBackdrop();

    // The ground and the two metal bands. Draw this before the content.
    void DrawBackdrop(Gs::DrawList& list);

    // The two parts of `DrawBackdrop`. A screen with a scene draws the ground, then the scene, then the bands.
    void DrawGround(Gs::DrawList& list);
    void DrawBands(Gs::DrawList& list);

    // The stripes, the scanlines and the dark corners. Draw this after the content.
    void DrawOverlay(Gs::DrawList& list);
}
