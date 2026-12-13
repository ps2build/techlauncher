#include "Ui/HelpOverlay.h"

#include "Gs/Display.h"
#include "Ui/ButtonMap.h"
#include "Ui/Layout.h"
#include "Ui/Palette.h"
#include "Ui/Widgets.h"

#include <span>
#include <string_view>

namespace Ui
{
    namespace
    {
        struct Control
        {
            std::string_view Keys;
            std::string_view Action;
        };

        // Each row is a control that works in the launcher.
        constexpr Control CONTROLS[] = {
            {"D-pad", "Move"},
            {"Cross", "Open or launch"},
            {"Circle", "Back"},
            {"Triangle", "Options"},
            {"L1 / R1", "Change section"},
            {"Left / Right", "Change device"},
            {"START", "Go to Home"},
            {"SELECT", "Show or close help"},
        };

        constexpr Hint HINTS[] = {{"O", "Close"}};
        constexpr std::string_view CLOSE_BUTTONS[] = {"SELECT"};

        constexpr i32 CONTROL_COUNT = static_cast<i32>(std::size(CONTROLS));
        constexpr i32 COLUMNS = 2;
        constexpr i32 GRID_ROWS = (CONTROL_COUNT + COLUMNS - 1) / COLUMNS;

        constexpr Gs::Color DIM_COLOUR = {4, 6, 9, Alpha(0.74f)};
        constexpr i32 DIM_TOP = Layout::BAND_HEIGHT;
        constexpr i32 DIM_HEIGHT = Gs::FRAME_HEIGHT - Layout::BAND_HEIGHT * 2;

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
        constexpr i32 GRID_HEIGHT = GRID_ROWS * CELL_HEIGHT + (GRID_ROWS - 1) * ROW_GAP;
        constexpr i32 PANEL_HEIGHT = (BORDER + PADDING_Y) * 2 + TITLE_HEIGHT + TITLE_GAP + GRID_HEIGHT;

        constexpr Gs::Rect PANEL = {(Gs::FRAME_WIDTH - PANEL_WIDTH) / 2, DIM_TOP + (DIM_HEIGHT - PANEL_HEIGHT) / 2,
                                    PANEL_WIDTH, PANEL_HEIGHT};

        void DrawControl(Gs::DrawList& list, const Control& control, const i32 index, const Fonts& fonts)
        {
            const i32 column = index % COLUMNS;
            const i32 row = index / COLUMNS;
            const i32 x = PANEL.X + INNER_LEFT + column * (COLUMN_WIDTH + COLUMN_GAP);
            const i32 top = PANEL.Y + BORDER + PADDING_Y + TITLE_HEIGHT + TITLE_GAP + row * (CELL_HEIGHT + ROW_GAP);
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

        if (wasOpen && isClose) help.IsOpen = false;
        if (!wasOpen && pad.WasPressed(Platform::Button::SELECT)) help.IsOpen = true;

        return wasOpen || help.IsOpen ? Platform::PadState{} : pad;
    }

    void DrawHelp(Gs::DrawList& list, const HelpOverlay& help, const Fonts& fonts)
    {
        if (!help.IsOpen) return;

        list.FillRect({0, DIM_TOP, Gs::FRAME_WIDTH, DIM_HEIGHT}, DIM_COLOUR);

        DrawPanelShadow(list, PANEL);
        DrawMetalPanel(list, PANEL);

        const i32 titleCentreY = PANEL.Y + BORDER + PADDING_Y + TITLE_HEIGHT / 2;
        DrawTextMiddle(list, fonts.Title, PANEL.X + INNER_LEFT, titleCentreY, "Controls", Palette::TEXT);

        for (i32 i = 0; i < CONTROL_COUNT; i++)
        {
            DrawControl(list, CONTROLS[i], i, fonts);
        }
    }

    Strip HelpStrip()
    {
        return {HINTS, {CLOSE_BUTTONS, "Close"}, false};
    }
}
