#include "Ui/ProgressBar.h"

#include "Ui/Palette.h"

namespace Ui
{
    namespace
    {
        constexpr i32 BORDER = 1;

        void DrawFrame(Gs::DrawList& list, const Gs::Rect rect)
        {
            list.FillRect({rect.X, rect.Y, rect.Width, BORDER}, Palette::LINE);
            list.FillRect({rect.X, rect.Y + rect.Height - BORDER, rect.Width, BORDER}, Palette::LINE);
            list.FillRect({rect.X, rect.Y + BORDER, BORDER, rect.Height - BORDER * 2}, Palette::LINE);
            list.FillRect({rect.X + rect.Width - BORDER, rect.Y + BORDER, BORDER, rect.Height - BORDER * 2},
                          Palette::LINE);
        }
    }

    void DrawProgressBar(Gs::DrawList& list, const Gs::Rect rect, const u8 percent)
    {
        const Gs::Rect inner = {rect.X + BORDER, rect.Y + BORDER, rect.Width - BORDER * 2, rect.Height - BORDER * 2};
        const i32 filled = inner.Width * (percent > 100 ? 100 : percent) / 100;

        list.FillRect(rect, Palette::GLASS);
        if (filled > 0) list.FillRect({inner.X, inner.Y, filled, inner.Height}, Palette::FOCUS);

        DrawFrame(list, rect);
    }
}
