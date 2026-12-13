#include "Ui/PulseSquare.h"

#include "Motion/Loop.h"
#include "Ui/Palette.h"

#include <cmath>

namespace Ui
{
    namespace
    {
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

    float PulseOpacity()
    {
        return 1.0f - (1.0f - LOWEST_OPACITY) * Motion::SwingOf(Motion::Token::PULSE);
    }

    i32 DrawPulseSquare(Gs::DrawList& list, const i32 x, const i32 centreY, const Gs::Color color)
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
        faded.A = Alpha(PulseOpacity() * static_cast<float>(color.A) / static_cast<float>(Alpha(1.0f)));

        list.DrawOutline(points, faded);
        return PULSE_SQUARE_SIZE;
    }
}
