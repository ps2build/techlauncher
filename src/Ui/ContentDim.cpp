#include "Ui/ContentDim.h"

#include "Gs/Display.h"
#include "Ui/Layout.h"
#include "Ui/Palette.h"

#include <algorithm>

namespace Ui
{
    namespace
    {
        constexpr float PEAK_OPACITY = 0.74f;
        constexpr Gs::Rect AREA = {0, Layout::BAND_HEIGHT, Gs::FRAME_WIDTH, Gs::FRAME_HEIGHT - Layout::BAND_HEIGHT * 2};
    }

    void UpdateContentDim(ContentDim& dim, const bool isDimmed)
    {
        const Motion::Move& move = isDimmed ? Motion::Token::DIM_IN : Motion::Token::DIM_OUT;

        Motion::Start(dim.Opacity, move, Motion::Values<1>{isDimmed ? 1.0f : 0.0f});
    }

    void CoverContent(ContentDim& dim)
    {
        Motion::Settle(dim.Cover, Motion::Values<1>{1.0f});
        Motion::Start(dim.Cover, Motion::Token::SECTION_ENTER, Motion::Values<1>{0.0f});
    }

    void DrawContentDim(Gs::DrawList& list, const ContentDim& dim)
    {
        const float opacity = std::max(Motion::ValueOf(dim.Opacity)[0], Motion::ValueOf(dim.Cover)[0]);
        const u8 alpha = Alpha(PEAK_OPACITY * opacity);
        if (alpha == 0) return;

        list.FillRect(AREA, {4, 6, 9, alpha});
    }
}
