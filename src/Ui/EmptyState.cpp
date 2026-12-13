#include "Ui/EmptyState.h"

#include "Ui/Layout.h"
#include "Ui/Palette.h"
#include "Ui/Widgets.h"

namespace Ui
{
    namespace
    {
        constexpr i32 CENTRE_X = (Layout::SAFE_LEFT + Layout::SAFE_RIGHT) / 2;
        constexpr i32 CENTRE_Y = (Layout::CONTENT_TOP + Layout::CONTENT_BOTTOM) / 2;

        constexpr i32 BOX = 84;
        constexpr i32 GAP = 14;
        constexpr i32 TEXT_HEIGHT = 34;
        constexpr i32 TOP = CENTRE_Y - (BOX + GAP + TEXT_HEIGHT) / 2;
    }

    void DrawEmptyState(Gs::DrawList& list, const std::string_view text, const Fonts& fonts)
    {
        const i32 boxLeft = CENTRE_X - BOX / 2;
        const i32 textWidth = Gs::MeasureText(*fonts.Headline.Data, text);
        const i32 textCentreY = TOP + BOX + GAP + TEXT_HEIGHT / 2;

        DrawGlass(list, {boxLeft, TOP, BOX, BOX}, Palette::GLASS, 0.09f, 3, Corners::SQUARE);
        DrawDashedFrame(list, {boxLeft, TOP, BOX, BOX}, Palette::DIM);
        DrawTextMiddle(list, fonts.Headline, CENTRE_X - textWidth / 2, textCentreY, text, Palette::TEXT);
    }
}
