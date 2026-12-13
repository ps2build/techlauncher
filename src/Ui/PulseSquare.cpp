#include "Ui/PulseSquare.h"

#include "Motion/Curve.h"
#include "Ui/Motion.h"
#include "Ui/Palette.h"

#include <cmath>

namespace Ui
{
    namespace
    {
        constexpr float SECONDS_PER_PULSE = 1.6f;
        constexpr float LOWEST_OPACITY = 0.3f;

        // The CSS box is 6 pixels with a border of 1.5 pixels. The line is drawn 1 pixel wide on the middle of the
        // border.
        constexpr float FRAME_WIDTH = 1.5f;
        constexpr float HALF_SIDE = (static_cast<float>(PULSE_SQUARE_SIZE) - FRAME_WIDTH) / 2.0f;

        Gs::FinePoint FinePointAt(const float x, const float y)
        {
            return {static_cast<i32>(std::lround(x * Gs::SUBPIXELS)), static_cast<i32>(std::lround(y * Gs::SUBPIXELS))};
        }
    }

    float PulseOpacity(const u32 frame)
    {
        const float turns = TurnsAt(frame, SECONDS_PER_PULSE);
        const bool isFalling = turns < 0.5f;
        const float half = isFalling ? turns * 2.0f : (turns - 0.5f) * 2.0f;
        const float eased = Motion::Ease(Motion::EASE_IN_OUT, half);

        return isFalling ? 1.0f - (1.0f - LOWEST_OPACITY) * eased : LOWEST_OPACITY + (1.0f - LOWEST_OPACITY) * eased;
    }

    i32 DrawPulseSquare(Gs::DrawList& list, const i32 x, const i32 centreY, const u32 frame, const Gs::Color color)
    {
        const float centreX = static_cast<float>(x) + static_cast<float>(PULSE_SQUARE_SIZE) / 2.0f;
        const float middle = static_cast<float>(centreY);
        const Gs::FinePoint points[4] = {
            FinePointAt(centreX - HALF_SIDE, middle - HALF_SIDE),
            FinePointAt(centreX + HALF_SIDE, middle - HALF_SIDE),
            FinePointAt(centreX + HALF_SIDE, middle + HALF_SIDE),
            FinePointAt(centreX - HALF_SIDE, middle + HALF_SIDE),
        };

        Gs::Color faded = color;
        faded.A = Alpha(PulseOpacity(frame) * static_cast<float>(color.A) / static_cast<float>(Alpha(1.0f)));

        list.DrawOutline(points, faded);
        return PULSE_SQUARE_SIZE;
    }
}
