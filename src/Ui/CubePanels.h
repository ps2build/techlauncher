#pragma once

#include "Gs/DrawList.h"
#include "Ui/CubeView.h"

namespace Ui
{
    // A point on the screen in 1/16 pixel.
    struct ScreenPoint
    {
        float X = 0.0f;
        float Y = 0.0f;
    };

    inline constexpr usize MAX_PANEL_CORNERS = 12;

    // A convex flat shape of one tone. `Tint` has the red, green and blue values, `Alpha` is the weight from 0 to 1.
    struct Panel
    {
        ScreenPoint Corners[MAX_PANEL_CORNERS];
        usize Count = 0;
        Gs::Color Tint;
        float Alpha = 0.0f;
    };

    inline constexpr usize MAX_PANELS = 24;
    inline constexpr usize MAX_VISIBLE_FACES = 3;

    // The panels of one cube in the order of drawing, and the outlines of the outer faces that the viewer sees, each with the
    // weight of its face.
    struct CubePanels
    {
        Panel Items[MAX_PANELS];
        usize Count = 0;

        ScreenPoint Outlines[MAX_VISIBLE_FACES][4];
        float OutlineWeights[MAX_VISIBLE_FACES] = {};
        usize OutlineCount = 0;
    };

    // The glass cube as flat panels. Each outer face that the viewer sees is one panel. Through it the viewer sees the
    // other faces, moved by the refraction of that outer face only and cut to its outline. Two outer faces give two
    // different pictures of the inside, so the picture breaks at the edge between them.
    [[nodiscard]] CubePanels BuildCubePanels(const CubeShape& shape, const CubePose& pose, Gs::Color tint);
}
