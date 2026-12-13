#pragma once

#include "Core/Types.h"
#include "Gs/Display.h"

#include <array>

namespace Ui
{
    // The vignette is a map of alpha levels. One texel covers `VIGNETTE_CELL_X` by `VIGNETTE_CELL_Y` pixels of the UI
    // space. The map has one extra texel on each side of the frame, thus the GS reads the exact value at the edge of
    // the frame. The centre of the texel (`x`, `y`) is at the UI point ((x - 1 + 0.5) * cell, (y - 1 + 0.5) * cell).
    inline constexpr i32 VIGNETTE_CELL_X = 8;
    inline constexpr i32 VIGNETTE_CELL_Y = 9;
    inline constexpr i32 VIGNETTE_MARGIN = 1;
    inline constexpr i32 VIGNETTE_CELLS_ACROSS = Gs::FRAME_WIDTH / VIGNETTE_CELL_X;
    inline constexpr i32 VIGNETTE_CELLS_DOWN = Gs::FRAME_HEIGHT / VIGNETTE_CELL_Y;

    // The size of the map in texels. The GS needs a power of 2 for each side.
    inline constexpr i32 VIGNETTE_MAP_WIDTH = 128;
    inline constexpr i32 VIGNETTE_MAP_HEIGHT = 64;

    // The level of the darkest texel. The GS blend weight of a level is the level over 128.
    inline constexpr i32 VIGNETTE_MAX_LEVEL = 64;

    static_assert(Gs::FRAME_WIDTH % VIGNETTE_CELL_X == 0 && Gs::FRAME_HEIGHT % VIGNETTE_CELL_Y == 0);
    static_assert(VIGNETTE_CELLS_ACROSS + VIGNETTE_MARGIN * 2 <= VIGNETTE_MAP_WIDTH);
    static_assert(VIGNETTE_CELLS_DOWN + VIGNETTE_MARGIN * 2 <= VIGNETTE_MAP_HEIGHT);

    // The opacity of the black at the UI point (`x`, `y`), from 0 to 1, in full precision. The corners go dark outside
    // an ellipse that is centred a little above the middle of the frame.
    [[nodiscard]] float VignetteOpacityAt(float x, float y);

    // Writes the levels of the map, `VIGNETTE_MAP_WIDTH` times `VIGNETTE_MAP_HEIGHT` bytes, row after row.
    void BakeVignette(u8* levels);

    // A part of the map in texels.
    struct TexelRect
    {
        i32 X = 0;
        i32 Y = 0;
        i32 Width = 0;
        i32 Height = 0;
    };

    // The 4 parts of the map, top left, top right, bottom left and bottom right, that hold all dark texels and the
    // texels that the GS reads beside them. A part that has no dark texel has width 0.
    [[nodiscard]] std::array<TexelRect, 4> VignetteCorners(const u8* levels);
}
