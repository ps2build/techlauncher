#include "Ui/Swatch.h"

#include "Ui/Palette.h"

namespace Ui
{
    namespace
    {
        constexpr i32 RING_OFFSET = 2;
        constexpr i32 RING_WIDTH = 2;
        constexpr i32 RING_REACH = RING_OFFSET + RING_WIDTH;

        void DrawRing(Gs::DrawList& list, const Gs::Rect square)
        {
            const i32 left = square.X - RING_REACH;
            const i32 top = square.Y - RING_REACH;
            const i32 side = SWATCH_SIZE + RING_REACH * 2;
            const i32 inner = side - RING_WIDTH * 2;

            list.FillRect({left, top, side, RING_WIDTH}, Palette::TEXT);
            list.FillRect({left, top + side - RING_WIDTH, side, RING_WIDTH}, Palette::TEXT);
            list.FillRect({left, top + RING_WIDTH, RING_WIDTH, inner}, Palette::TEXT);
            list.FillRect({left + side - RING_WIDTH, top + RING_WIDTH, RING_WIDTH, inner}, Palette::TEXT);
        }
    }

    i32 DrawSwatch(Gs::DrawList& list, const i32 x, const i32 centreY, const Gs::Color color)
    {
        list.FillRect({x, centreY - SWATCH_SIZE / 2, SWATCH_SIZE, SWATCH_SIZE}, color);

        return SWATCH_SIZE;
    }

    void DrawSwatchRing(Gs::DrawList& list, const i32 x, const i32 centreY)
    {
        DrawRing(list, {x, centreY - SWATCH_SIZE / 2, SWATCH_SIZE, SWATCH_SIZE});
    }
}
