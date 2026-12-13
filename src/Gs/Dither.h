#pragma once

#include "Core/Types.h"

namespace Gs
{
    // A colour from 0 to 255 in each channel, with fractions.
    struct ExactColor
    {
        float R = 0.0f;
        float G = 0.0f;
        float B = 0.0f;
    };

    // The 16-bit texel (PSMCT16) for the pixel (`x`, `y`) of an image. Each channel keeps 5 bits. A blue-noise matrix
    // decides if the channel rounds up or down. The matrix is shifted for each channel, thus the noise of the
    // channels is not the same. The average of the texel values over an area is the exact colour. The texel shows
    // the value 8 times the channel when the GS reads it.
    [[nodiscard]] u16 DitherToTexel(const ExactColor& color, i32 x, i32 y);
}
