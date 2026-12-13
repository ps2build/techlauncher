#include "Ui/HelpOverlay.h"

#include "Gs/Display.h"
#include "Ui/ButtonMap.h"
#include "Ui/Layout.h"
#include "Ui/PanelRise.h"
#include "Ui/Palette.h"
#include "Ui/Widgets.h"

#include <span>
#include <string_view>

namespace Ui
{
    namespace
    {
        constexpr Hint HINTS[] = {{"O", "Close"}};
        constexpr std::string_view CLOSE_BUTTONS[] = {"SELECT"};

        constexpr i32 COLUMNS = 2;

        constexpr i32 DIM_TOP = Layout::BAND_HEIGHT;
        constexpr i32 DIM_HEIGHT = Gs::FRAME_HEIGHT - Layout::BAND_HEIGHT * 2;

        constexpr i32 PANEL_RISE = 8;

        constexpr i32 BORDER = 1;
        constexpr i32 PANEL_WIDTH = 620;
        constexpr i32 PADDING_X = 20;
        constexpr i32 PADDING_Y = 18;
        constexpr i32 TITLE_HEIGHT = 24;
        constexpr i32 TITLE_GAP = 10;
        constexpr i32 CELL_HEIGHT = 28;
        constexpr i32 ROW_GAP = 4;
        constexpr i32 COLUMN_GAP = 24;
        constexpr i32 KEY_GAP = 10;
        constexpr i32 KEY_MIN_WIDTH = 124;
        constexpr i32 KEY_PADDING_Y = 2;

        constexpr i32 INNER_LEFT = BORDER + PADDING_X;
        constexpr i32 INNER_WIDTH = PANEL_WIDTH - INNER_LEFT * 2;
        constexpr i32 COLUMN_WIDTH = (INNER_WIDTH - COLUMN_GAP) / COLUMNS;

        constexpr Gs::Rect PanelFor(const usize rowCount)
        {
            const i32 gridRows = (static_cast<i32>(rowCount) + COLUMNS - 1) / COLUMNS;
            const i32 gridHeight = gridRows * CELL_HEIGHT + (gridRows - 1) * ROW_GAP;
            const i32 height = (BORDER + PADDING_Y) * 2 + TITLE_HEIGHT + TITLE_GAP + gridHeight;

            return {(Gs::FRAME_WIDTH - PANEL_WIDTH) / 2, DIM_TOP + (DIM_HEIGHT - height) / 2, PANEL_WIDTH, height};
        }

        void DrawControl(Gs::DrawList& list, const Gs::Rect panel, const HelpRow& control, const i32 index,
                         const Fonts& fonts)
        {
            const i32 column = index % COLUMNS;
            const i32 row = index / COLUMNS;
            const i32 x = panel.X + INNER_LEFT + column * (COLUMN_WIDTH + COLUMN_GAP);
            const i32 top = panel.Y + BORDER + PADDING_Y + TITLE_HEIGHT + TITLE_GAP + row * (CELL_HEIGHT + ROW_GAP);
            const i32 centreY = top + CELL_HEIGHT / 2;

            const std::string_view keys = ButtonNameOf(control.Keys, ConfirmButton());
            const i32 keyWidth =
                DrawBadge(list, fonts.Badge, x, centreY, keys, Palette::TEXT, {KEY_MIN_WIDTH, KEY_PADDING_Y});
            DrawTextMiddle(list, fonts.Body, x + keyWidth + KEY_GAP, centreY, control.Action, Palette::TEXT);
        }
    }

    Platform::PadState UpdateHelp(HelpOverlay& help, const Platform::PadState pad)
    {
        const bool wasOpen = help.IsOpen;
        const bool isClose = pad.WasPressed(Platform::Button::SELECT) || pad.WasPressed(Platform::Button::CIRCLE);

        if (wasOpen && isClose)
        {
            help.IsOpen = false;
            StartSink(help.Rise);
        }

        if (!wasOpen && pad.WasPressed(Platform::Button::SELECT))
        {
            help.IsOpen = true;
            StartRise(help.Rise);
        }

        return wasOpen || help.IsOpen ? Platform::PadState{} : pad;
    }

    void DrawHelp(Gs::DrawList& list, const HelpOverlay& help, const HelpPage page, const Fonts& fonts)
    {
        if (!IsPanelDrawn(help.IsOpen, help.Rise)) return;

        HelpRow rows[MAX_HELP_ROWS];
        const usize count = HelpRowsOf(page, rows);
        Gs::Rect panel = PanelFor(count);
        panel.Y += RiseOffset(help.Rise, PANEL_RISE);

        DrawPanelShadow(list, panel);
        DrawMetalPanel(list, panel);

        const i32 titleCentreY = panel.Y + BORDER + PADDING_Y + TITLE_HEIGHT / 2;
        DrawTextMiddle(list, fonts.Title, panel.X + INNER_LEFT, titleCentreY, "Controls", Palette::TEXT);

        for (usize i = 0; i < count; i++)
        {
            DrawControl(list, panel, rows[i], static_cast<i32>(i), fonts);
        }
    }

    Strip HelpStrip()
    {
        return {HINTS, {CLOSE_BUTTONS, "Close"}, false};
    }
}
