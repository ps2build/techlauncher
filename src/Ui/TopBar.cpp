#include "Ui/TopBar.h"

#include "Platform/Clock.h"
#include "Ui/ClockLabel.h"
#include "Ui/Layout.h"
#include "Ui/Palette.h"
#include "Ui/Widgets.h"

#include <string_view>

namespace Ui
{
    namespace
    {
        constexpr i32 SECTION_COUNT = static_cast<i32>(Section::COUNT);
        constexpr std::string_view SECTION_NAMES[SECTION_COUNT] = {"Home", "Apps", "Files", "Tools", "Settings"};

        constexpr i32 ITEM_GAP = 20;
        constexpr i32 UNDERLINE_GAP = 3;

        // The current section is bold with a line below it. The text moves up to keep the text and the line centred.
        i32 DrawCurrentSection(Gs::DrawList& list, const i32 x, const std::string_view name, const Fonts& fonts)
        {
            const i32 lineHeight = fonts.TabStrong.Data->LineHeight;
            const i32 top = Layout::TOP_BAR_CENTRE - (lineHeight + UNDERLINE_GAP + UNDERLINE_HEIGHT) / 2;
            const i32 width = Gs::MeasureText(*fonts.TabStrong.Data, name);

            list.DrawText(fonts.TabStrong, x, top, name, Palette::TEXT);
            DrawUnderline(list, x, top + lineHeight + UNDERLINE_GAP, width);
            return width;
        }

        void DrawRegularSection(
            Gs::DrawList& list, const i32 x, const i32 slotWidth, const std::string_view name, const Fonts& fonts)
        {
            const i32 width = Gs::MeasureText(*fonts.Tab.Data, name);

            DrawTextMiddle(list, fonts.Tab, x + (slotWidth - width) / 2, Layout::TOP_BAR_CENTRE, name, Palette::DIM);
        }
    }

    void DrawTopBar(Gs::DrawList& list, const Section current, const Fonts& fonts)
    {
        i32 x = Layout::SAFE_LEFT;
        x += DrawBadge(list, fonts.Badge, x, Layout::TOP_BAR_CENTRE, "L1", Palette::DIM) + ITEM_GAP;

        for (i32 i = 0; i < SECTION_COUNT; i++)
        {
            const std::string_view name = SECTION_NAMES[i];
            const i32 slotWidth = Gs::MeasureText(*fonts.TabStrong.Data, name);

            if (i == static_cast<i32>(current))
            {
                DrawCurrentSection(list, x, name, fonts);
            }
            else
            {
                DrawRegularSection(list, x, slotWidth, name, fonts);
            }

            x += slotWidth + ITEM_GAP;
        }

        DrawBadge(list, fonts.Badge, x, Layout::TOP_BAR_CENTRE, "R1", Palette::DIM);

        DrawClockLabel(list, fonts.Body, Layout::SAFE_RIGHT, Layout::TOP_BAR_CENTRE, Platform::CurrentTime(),
                       Palette::DIM);
    }
}
