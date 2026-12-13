#include "Gs/Dither.h"

#include "Assets/BlueNoise.h"

#include <cmath>

namespace Gs
{
    namespace
    {
        constexpr i32 MATRIX_MASK = Assets::BLUE_NOISE_SIZE - 1;
        constexpr float MATRIX_CELLS = static_cast<float>(Assets::BLUE_NOISE_SIZE * Assets::BLUE_NOISE_SIZE);

        constexpr float CHANNEL_STEP = 8.0f;
        constexpr i32 CHANNEL_MAXIMUM = 31;

        constexpr u16 OPAQUE_BIT = 0x8000;

        // The shift of the matrix for each channel, in pixels.
        constexpr i32 GREEN_SHIFT_X = 23;
        constexpr i32 GREEN_SHIFT_Y = 41;
        constexpr i32 BLUE_SHIFT_X = 47;
        constexpr i32 BLUE_SHIFT_Y = 13;

        // A value from 0 up to but not including 1, in steps of 1 / 4096.
        float ThresholdAt(const i32 x, const i32 y)
        {
            const u16 rank = Assets::BLUE_NOISE[(y & MATRIX_MASK) * Assets::BLUE_NOISE_SIZE + (x & MATRIX_MASK)];

            return (static_cast<float>(rank) + 0.5f) / MATRIX_CELLS;
        }

        u16 Channel(const float value, const float threshold)
        {
            const i32 level = static_cast<i32>(std::floor(value / CHANNEL_STEP + threshold));

            if (level < 0) return 0;

            return static_cast<u16>(level > CHANNEL_MAXIMUM ? CHANNEL_MAXIMUM : level);
        }
    }

    u16 DitherToTexel(const ExactColor& color, const i32 x, const i32 y)
    {
        const u16 red = Channel(color.R, ThresholdAt(x, y));
        const u16 green = Channel(color.G, ThresholdAt(x + GREEN_SHIFT_X, y + GREEN_SHIFT_Y));
        const u16 blue = Channel(color.B, ThresholdAt(x + BLUE_SHIFT_X, y + BLUE_SHIFT_Y));

        return static_cast<u16>(OPAQUE_BIT | blue << 10 | green << 5 | red);
    }
}
