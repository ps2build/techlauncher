#pragma once

#include "Core/Types.h"

namespace Ui::Layout
{
    // The safe area is 5% of the frame on each side.
    inline constexpr i32 SAFE_LEFT = 48;
    inline constexpr i32 SAFE_RIGHT = 912;
    inline constexpr i32 SAFE_TOP = 27;
    inline constexpr i32 SAFE_BOTTOM = 513;

    inline constexpr i32 BAND_HEIGHT = 68;
    inline constexpr i32 BAR_HEIGHT = 34;
    inline constexpr i32 BAR_GAP = 10;

    inline constexpr i32 TOP_BAR_CENTRE = SAFE_TOP + BAR_HEIGHT / 2;
    inline constexpr i32 STRIP_CENTRE = SAFE_BOTTOM - BAR_HEIGHT / 2;

    inline constexpr i32 CONTENT_TOP = SAFE_TOP + BAR_HEIGHT + BAR_GAP;
    inline constexpr i32 CONTENT_BOTTOM = SAFE_BOTTOM - BAR_HEIGHT - BAR_GAP;

    inline constexpr i32 RAIL_WIDTH = 206;
    inline constexpr i32 RAIL_GAP = 16;
    inline constexpr i32 MAIN_LEFT = SAFE_LEFT + RAIL_WIDTH + RAIL_GAP;
}
