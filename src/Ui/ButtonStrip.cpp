#include "Ui/ButtonStrip.h"

#include "Ui/ButtonMap.h"
#include "Ui/Layout.h"
#include "Ui/Palette.h"
#include "Ui/Widgets.h"

#include <string_view>

namespace Ui
{
    namespace
    {
        constexpr i32 HINT_GAP = 18;
        constexpr i32 LABEL_GAP = 7;
        constexpr i32 ACTIVITY_GAP = 8;

        void DrawActivity(Gs::DrawList& list, const std::string_view text, const u32 frame, const Fonts& fonts)
        {
            if (text.empty()) return;

            const i32 textWidth =
                DrawTextRight(list, fonts.Detail, Layout::SAFE_RIGHT, Layout::STRIP_CENTRE, text, Palette::DIM);

            DrawSpinner(list, Layout::SAFE_RIGHT - textWidth - ACTIVITY_GAP - SPINNER_SIZE, Layout::STRIP_CENTRE, frame,
                        Palette::DIM);
        }

        // Returns the x position after the hint and its gap.
        i32 DrawBadgeHint(Gs::DrawList& list, const BadgeHint& hint, i32 x, const Fonts& fonts)
        {
            if (hint.Names.empty()) return x;

            for (const std::string_view name : hint.Names)
            {
                x += DrawBadge(list, fonts.BadgeSmall, x, Layout::STRIP_CENTRE, name, Palette::TEXT) + LABEL_GAP;
            }

            return x + DrawTextMiddle(list, fonts.Body, x, Layout::STRIP_CENTRE, hint.Label, Palette::TEXT) + HINT_GAP;
        }
    }

    void DrawButtonStrip(Gs::DrawList& list, const Strip& strip, const std::string_view activity, const u32 frame,
                         const Fonts& fonts)
    {
        i32 x = Layout::SAFE_LEFT;

        for (const Hint& hint : strip.Hints)
        {
            const std::string_view symbol = HintSymbolOf(hint.Symbol, ConfirmButton());

            x += DrawTextMiddle(list, fonts.Symbols, x, Layout::STRIP_CENTRE, symbol, Palette::FOCUS) + LABEL_GAP;
            x += DrawTextMiddle(list, fonts.Body, x, Layout::STRIP_CENTRE, hint.Label, Palette::TEXT) + HINT_GAP;
        }

        x = DrawBadgeHint(list, strip.Badges, x, fonts);

        for (const BadgeHint& badges : strip.MoreBadges)
        {
            x = DrawBadgeHint(list, badges, x, fonts);
        }

        if (strip.HasStart)
        {
            x += DrawBadge(list, fonts.BadgeSmall, x, Layout::STRIP_CENTRE, "START", Palette::TEXT) + LABEL_GAP;
            DrawTextMiddle(list, fonts.Body, x, Layout::STRIP_CENTRE, "Home", Palette::TEXT);
        }

        DrawActivity(list, activity, frame, fonts);
    }
}
