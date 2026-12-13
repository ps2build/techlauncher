#pragma once

#include "Core/Types.h"
#include "Gs/Display.h"
#include "Ui/Layout.h"

namespace Ui
{
    // The rows that one band covers: the band, the border row and the 2 rows of the shadow.
    inline constexpr i32 BAND_SHADOW_ROWS = 2;
    inline constexpr i32 CHROME_ROWS = Layout::BAND_HEIGHT + 1 + BAND_SHADOW_ROWS;

    // The image of the two bands. The rows of the top band are first. The rows of the bottom band follow. The image
    // is as wide as the frame.
    inline constexpr i32 BANDS_IMAGE_HEIGHT = CHROME_ROWS * 2;

    // The ground between the bands. The image is a column that repeats across the frame. Its first row is the frame
    // row `GROUND_FIRST_ROW`.
    inline constexpr i32 GROUND_IMAGE_WIDTH = 64;
    inline constexpr i32 GROUND_FIRST_ROW = CHROME_ROWS;
    inline constexpr i32 GROUND_ROWS = Gs::FRAME_HEIGHT - CHROME_ROWS * 2;

    // Computes the opaque chrome of the frame in full precision, and rounds it to 15 bits with a blue-noise dither.
    // Each function writes PSMCT16 texels. The buffer has the size of the image in pixels.
    void BakeGround(u16* pixels);
    void BakeBands(u16* pixels);
}
