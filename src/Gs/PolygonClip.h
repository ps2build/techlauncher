#pragma once

#include "Core/Types.h"

#include <span>

namespace Gs
{
    // A corner of a polygon with an alpha value. `X` and `Y` are in pixels. `Alpha` is a GS alpha value as a float: 128
    // is opaque. The value can be outside 0 to 128 before the polygon is clipped.
    struct AlphaVertex
    {
        float X = 0.0f;
        float Y = 0.0f;
        float Alpha = 0.0f;
    };

    // The edges are in pixels. A point on an edge is inside.
    struct ClipBox
    {
        float Left = 0.0f;
        float Top = 0.0f;
        float Right = 0.0f;
        float Bottom = 0.0f;
    };

    inline constexpr usize MAX_CLIPPED_CORNERS = 24;

    struct ClippedPolygon
    {
        AlphaVertex Corners[MAX_CLIPPED_CORNERS];
        usize Count = 0;
    };

    // Cuts a convex polygon at the edges of `box`. The alpha value of a new corner is between the alpha values of the
    // corners of the edge that it cuts. A polygon with more than 12 corners is cut off at 12.
    [[nodiscard]] ClippedPolygon ClipPolygon(std::span<const AlphaVertex> corners, const ClipBox& box);
}
