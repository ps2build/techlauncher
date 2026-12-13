#include "Ui/StepperArrow.h"

#include <array>

namespace Ui
{
    namespace
    {
        constexpr i32 HALF = STEPPER_ARROW_SIZE / 2;

        Gs::FineVertex VertexAt(const i32 x, const i32 y, const Gs::Color color)
        {
            return {{x * Gs::SUBPIXELS, y * Gs::SUBPIXELS}, color};
        }
    }

    i32 DrawStepperArrow(Gs::DrawList& list, const i32 x, const i32 centreY, const ArrowSide side,
                         const Gs::Color color)
    {
        const i32 top = centreY - HALF;
        const i32 bottom = centreY + HALF;

        if (side == ArrowSide::LEFT)
        {
            const std::array<Gs::FineVertex, 3> corners = {VertexAt(x + HALF, centreY, color),
                                                           VertexAt(x + STEPPER_ARROW_SIZE, top, color),
                                                           VertexAt(x + STEPPER_ARROW_SIZE, bottom, color)};

            list.FillConvexPolygon(corners);
            return STEPPER_ARROW_SIZE;
        }

        const std::array<Gs::FineVertex, 3> corners = {VertexAt(x, top, color), VertexAt(x + HALF, centreY, color),
                                                       VertexAt(x, bottom, color)};

        list.FillConvexPolygon(corners);
        return STEPPER_ARROW_SIZE;
    }
}
