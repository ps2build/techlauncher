#include "Ui/ButtonStrip.h"

#include "Gs/Font.h"
#include "Ui/ButtonMap.h"
#include "Ui/Layout.h"
#include "Ui/Palette.h"
#include "Ui/StripFit.h"
#include "Ui/Widgets.h"

#include <string_view>

namespace Ui
{
    namespace
    {
        constexpr i32 HINT_GAP = 18;
        constexpr i32 LABEL_GAP = 7;
        constexpr i32 ACTIVITY_GAP = 8;
        constexpr usize MAX_ITEMS = 16;

        void DrawActivity(Gs::DrawList& list, const std::string_view text, const u32 frame, const Fonts& fonts)
        {
            if (text.empty()) return;

            const i32 textWidth =
                DrawTextRight(list, fonts.Detail, Layout::SAFE_RIGHT, Layout::STRIP_CENTRE, text, Palette::DIM);

            DrawSpinner(list, Layout::SAFE_RIGHT - textWidth - ACTIVITY_GAP - SPINNER_SIZE, Layout::STRIP_CENTRE, frame,
                        Palette::DIM);
        }

        i32 MeasureHint(const Hint& hint, const Fonts& fonts)
        {
            const std::string_view symbol = HintSymbolOf(hint.Symbol, ConfirmButton());

            return Gs::MeasureText(*fonts.Symbols.Data, symbol) + LABEL_GAP + Gs::MeasureText(*fonts.Body.Data, hint.Label);
        }

        i32 MeasureBadgeHint(const BadgeHint& hint, const Fonts& fonts)
        {
            i32 width = 0;

            for (const std::string_view name : hint.Names)
            {
                width += MeasureBadge(fonts.BadgeSmall, name) + LABEL_GAP;
            }

            return width + Gs::MeasureText(*fonts.Body.Data, hint.Label);
        }

        i32 MeasureStart(const Fonts& fonts)
        {
            return MeasureBadge(fonts.BadgeSmall, "START") + LABEL_GAP + Gs::MeasureText(*fonts.Body.Data, "Home");
        }

        // The items are the hints, each badge hint that has names, and START if the strip has it.
        usize MeasureItems(const Strip& strip, const Fonts& fonts, i32 (&widths)[MAX_ITEMS])
        {
            usize count = 0;

            for (const Hint& hint : strip.Hints)
            {
                if (count < MAX_ITEMS) widths[count++] = MeasureHint(hint, fonts);
            }

            if (!strip.Badges.Names.empty() && count < MAX_ITEMS) widths[count++] = MeasureBadgeHint(strip.Badges, fonts);

            for (const BadgeHint& badges : strip.MoreBadges)
            {
                if (!badges.Names.empty() && count < MAX_ITEMS) widths[count++] = MeasureBadgeHint(badges, fonts);
            }

            if (strip.HasStart && count < MAX_ITEMS) widths[count++] = MeasureStart(fonts);

            return count;
        }

        i32 DrawHint(Gs::DrawList& list, const Hint& hint, i32 x, const Fonts& fonts)
        {
            const std::string_view symbol = HintSymbolOf(hint.Symbol, ConfirmButton());

            x += DrawTextMiddle(list, fonts.Symbols, x, Layout::STRIP_CENTRE, symbol, Palette::FOCUS) + LABEL_GAP;
            return x + DrawTextMiddle(list, fonts.Body, x, Layout::STRIP_CENTRE, hint.Label, Palette::TEXT) + HINT_GAP;
        }

        i32 DrawBadgeHint(Gs::DrawList& list, const BadgeHint& hint, i32 x, const Fonts& fonts)
        {
            for (const std::string_view name : hint.Names)
            {
                x += DrawBadge(list, fonts.BadgeSmall, x, Layout::STRIP_CENTRE, name, Palette::TEXT) + LABEL_GAP;
            }

            return x + DrawTextMiddle(list, fonts.Body, x, Layout::STRIP_CENTRE, hint.Label, Palette::TEXT) + HINT_GAP;
        }

        void DrawStart(Gs::DrawList& list, i32 x, const Fonts& fonts)
        {
            x += DrawBadge(list, fonts.BadgeSmall, x, Layout::STRIP_CENTRE, "START", Palette::TEXT) + LABEL_GAP;
            DrawTextMiddle(list, fonts.Body, x, Layout::STRIP_CENTRE, "Home", Palette::TEXT);
        }

        void DrawItems(Gs::DrawList& list, const Strip& strip, const usize count, const Fonts& fonts)
        {
            i32 x = Layout::SAFE_LEFT;
            usize index = 0;

            for (const Hint& hint : strip.Hints)
            {
                if (index++ < count) x = DrawHint(list, hint, x, fonts);
            }

            if (!strip.Badges.Names.empty() && index++ < count) x = DrawBadgeHint(list, strip.Badges, x, fonts);

            for (const BadgeHint& badges : strip.MoreBadges)
            {
                if (!badges.Names.empty() && index++ < count) x = DrawBadgeHint(list, badges, x, fonts);
            }

            if (strip.HasStart && index < count) DrawStart(list, x, fonts);
        }
    }

    void DrawButtonStrip(Gs::DrawList& list, const Strip& strip, const std::string_view activity, const u32 frame,
                         const i32 reservedRight, const Fonts& fonts)
    {
        const i32 reserved = reservedRight > 0 ? reservedRight + HINT_GAP : 0;
        const i32 available = Layout::SAFE_RIGHT - reserved - Layout::SAFE_LEFT;

        i32 widths[MAX_ITEMS];
        const usize total = MeasureItems(strip, fonts, widths);
        const usize count = CountFittingItems({widths, total}, HINT_GAP, available);

        DrawItems(list, strip, count, fonts);
        DrawActivity(list, activity, frame, fonts);
    }
}
