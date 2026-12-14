#include "Ui/OptionsMenu.h"

#include "Gs/Display.h"
#include "Motion/Timeline.h"
#include "Storage/Device.h"
#include "Ui/Layout.h"
#include "Ui/Palette.h"
#include "Ui/PanelRise.h"
#include "Ui/StepperArrow.h"
#include "Ui/Widgets.h"

#include <algorithm>
#include <cstdlib>

namespace Ui
{
    namespace
    {
        constexpr Hint HINTS[] = {
            {"X", "Choose"},
            {"O", "Close menu"},
        };

        constexpr i32 PANEL_WIDTH = 256;
        constexpr i32 PANEL_TOP = Layout::CONTENT_TOP + 46;
        constexpr i32 PANEL_LEFT = Layout::SAFE_RIGHT - PANEL_WIDTH;
        constexpr i32 PANEL_RISE = 12;
        constexpr i32 BORDER = 1;
        constexpr i32 PANEL_PADDING = 8;
        constexpr i32 ROW_HEIGHT = 26;
        constexpr i32 ROW_GAP = 2;
        constexpr i32 ROW_PADDING_X = 10;
        constexpr i32 HEADER_HEIGHT = 22;

        constexpr i32 ROWS_INSET = BORDER + PANEL_PADDING;

        // The value box sits between two arrows. The label has the room to the left of the left arrow. The box is as wide
        // as the longest name of a device, but not narrower than `VALUE_MIN_WIDTH`.
        constexpr i32 ARROW_GAP = 4;
        constexpr i32 VALUE_MIN_WIDTH = 84;
        constexpr i32 VALUE_PADDING = 6;

        i32 ValueWidthOf(const Gs::Font& font)
        {
            i32 width = VALUE_MIN_WIDTH;

            for (usize i = 0; i < Storage::DEVICE_COUNT; i++)
            {
                const char* const label = Storage::Describe(static_cast<Storage::DeviceId>(i)).Label;

                width = std::max(width, Gs::MeasureText(font, label) + VALUE_PADDING);
            }

            return width;
        }

        // The space that the header line takes above the first row.
        i32 HeaderSpace(const OptionsMenu& menu)
        {
            return menu.Header.IsEmpty() ? 0 : HEADER_HEIGHT + ROW_GAP;
        }

        i32 ShiftOf(const OptionsMenu& menu)
        {
            return RiseOffset(menu.Rise, PANEL_RISE);
        }

        Gs::Rect PanelRect(const OptionsMenu& menu)
        {
            const i32 rows = static_cast<i32>(menu.Count);
            const i32 height = ROWS_INSET * 2 + HeaderSpace(menu) + rows * ROW_HEIGHT + (rows - 1) * ROW_GAP;

            return {PANEL_LEFT + ShiftOf(menu), PANEL_TOP, PANEL_WIDTH, height};
        }

        Gs::Rect RowRect(const OptionsMenu& menu, const usize index, const i32 shift = 0)
        {
            const i32 y = PANEL_TOP + ROWS_INSET + HeaderSpace(menu) + static_cast<i32>(index) * (ROW_HEIGHT + ROW_GAP);

            return {PANEL_LEFT + shift + ROWS_INSET, y, PANEL_WIDTH - ROWS_INSET * 2, ROW_HEIGHT};
        }

        // The row that the pane covers most: the text of this row has the colour for the solid pane.
        usize RowUnder(const OptionsMenu& menu, const Gs::Rect pane)
        {
            const i32 paneCentre = pane.Y + pane.Height / 2;
            usize nearest = 0;
            i32 nearestDistance = Gs::FRAME_HEIGHT;

            for (usize i = 0; i < menu.Count; i++)
            {
                const Gs::Rect row = RowRect(menu, i);
                const i32 distance = std::abs(row.Y + row.Height / 2 - paneCentre);

                if (distance >= nearestDistance) continue;

                nearest = i;
                nearestDistance = distance;
            }

            return nearest;
        }

        i32 StepOf(const Platform::PadState pad)
        {
            if (pad.DidRepeat(Platform::Button::UP)) return -1;

            return pad.DidRepeat(Platform::Button::DOWN) ? 1 : 0;
        }

        // A new press at an end moves the focus to the other end. A held button stops at the end.
        i32 NextFocus(const OptionsMenu& menu, const Platform::PadState pad)
        {
            const i32 last = static_cast<i32>(menu.Count) - 1;
            const i32 target = menu.Focus + StepOf(pad);

            const bool isNewPress = pad.WasPressed(Platform::Button::UP) || pad.WasPressed(Platform::Button::DOWN);
            if (isNewPress && target < 0) return last;
            if (isNewPress && target > last) return 0;

            return std::clamp(target, 0, last);
        }

        void MoveFocus(OptionsMenu& menu, const Platform::PadState pad)
        {
            const i32 focusBefore = menu.Focus;

            menu.Focus = NextFocus(menu, pad);
            if (menu.Focus != focusBefore) Motion::Restart(menu.Active);
            MoveFocusPane(menu.Glide, RowRect(menu, static_cast<usize>(menu.Focus)));
        }

        MenuAction ValueStepOf(const MenuRow& row, const Platform::PadState pad)
        {
            if (row.Value.empty()) return MenuAction::NONE;
            if (pad.WasPressed(Platform::Button::LEFT)) return MenuAction::VALUE_PREVIOUS;

            const bool isNext = pad.WasPressed(Platform::Button::RIGHT) || pad.WasPressed(Platform::Button::CROSS);
            return isNext ? MenuAction::VALUE_NEXT : MenuAction::NONE;
        }

        void DrawValueRow(Gs::DrawList& list, const Gs::Rect rect, const MenuRow& row, const bool isFocus,
                          const Fonts& fonts)
        {
            const i32 centreY = rect.Y + rect.Height / 2;
            const i32 valueWidth = ValueWidthOf(*fonts.Small.Data);
            const i32 textX = rect.X + ROW_PADDING_X;
            const i32 rightArrowX = rect.X + rect.Width - ROW_PADDING_X - STEPPER_ARROW_SIZE;
            const i32 valueRight = rightArrowX - ARROW_GAP;
            const i32 leftArrowX = valueRight - valueWidth - ARROW_GAP - STEPPER_ARROW_SIZE;
            const i32 labelWidth = leftArrowX - ARROW_GAP - textX;

            if (!isFocus)
            {
                DrawTextFitted(list, fonts.Body, textX, centreY, labelWidth, row.Label, Palette::TEXT);
                DrawTextRight(list, fonts.Small, valueRight, centreY, row.Value, Palette::DIM);
                return;
            }

            DrawTextFitted(list, fonts.BodyStrong, textX, centreY, labelWidth, row.Label, Palette::INK);
            DrawTextFittedCentred(list, fonts.Small, valueRight - valueWidth / 2, centreY, valueWidth, row.Value,
                                  Palette::INK);
            DrawStepperArrow(list, leftArrowX, centreY, ArrowSide::LEFT, Palette::INK);
            DrawStepperArrow(list, rightArrowX, centreY, ArrowSide::RIGHT, Palette::INK);
        }

        void DrawRow(Gs::DrawList& list, const Gs::Rect rect, const MenuRow& row, const bool isFocus,
                     const float activeSeconds, const Fonts& fonts)
        {
            if (!row.Value.empty())
            {
                DrawValueRow(list, rect, row, isFocus, fonts);
                return;
            }

            const i32 centreY = rect.Y + rect.Height / 2;
            const i32 textWidth = rect.Width - ROW_PADDING_X * 2;
            const i32 textX = rect.X + ROW_PADDING_X;

            if (!isFocus)
            {
                DrawTextFitted(list, fonts.Body, textX, centreY, textWidth, row.Label, Palette::TEXT);
                return;
            }

            DrawTextMarquee(list, fonts.BodyStrong, textX, centreY, textWidth, row.Label, Palette::INK, activeSeconds);
        }
    }

    void SetMenuHeader(OptionsMenu& menu, const std::string_view header)
    {
        menu.Header.Assign(header);
        ReplaceFocusPane(menu.Glide, RowRect(menu, static_cast<usize>(menu.Focus)));
    }

    void OpenMenu(OptionsMenu& menu, const std::span<const MenuRow> rows)
    {
        if (rows.empty()) return;

        menu.Count = std::min(rows.size(), MAX_MENU_ROWS);
        for (usize i = 0; i < menu.Count; i++)
        {
            menu.Rows[i] = rows[i];
        }

        menu.Focus = 0;
        Motion::Restart(menu.Active);
        menu.Header.Clear();
        menu.IsOpen = true;
        ReplaceFocusPane(menu.Glide, RowRect(menu, 0));
        StartRise(menu.Rise);
    }

    MenuAction UpdateMenu(OptionsMenu& menu, const Platform::PadState pad)
    {
        const MenuAction valueStep = ValueStepOf(menu.Rows[menu.Focus], pad);
        if (valueStep != MenuAction::NONE) return valueStep;

        if (pad.WasPressed(Platform::Button::CROSS))
        {
            menu.IsOpen = false;
            return menu.Rows[menu.Focus].Action;
        }

        if (pad.WasPressed(Platform::Button::CIRCLE) || pad.WasPressed(Platform::Button::TRIANGLE))
        {
            menu.IsOpen = false;
            return MenuAction::NONE;
        }

        MoveFocus(menu, pad);
        return MenuAction::NONE;
    }

    void DrawMenu(Gs::DrawList& list, const OptionsMenu& menu, const Fonts& fonts)
    {
        if (!menu.IsOpen) return;

        const Gs::Rect panel = PanelRect(menu);
        const i32 shift = ShiftOf(menu);

        DrawPanelShadow(list, panel);
        DrawMetalPanel(list, panel);

        if (!menu.Header.IsEmpty())
        {
            DrawTextFitted(list, fonts.Small, PANEL_LEFT + ShiftOf(menu) + ROWS_INSET + ROW_PADDING_X,
                           PANEL_TOP + ROWS_INSET + HEADER_HEIGHT / 2, PANEL_WIDTH - ROWS_INSET * 2 - ROW_PADDING_X * 2,
                           menu.Header.View(), Palette::DIM);
        }

        Gs::Rect pane = PaneOf(menu.Glide);
        pane.X += shift;
        DrawRowPane(list, pane, RowLook::SOLID);

        const usize paneRow = RowUnder(menu, pane);

        for (usize i = 0; i < menu.Count; i++)
        {
            DrawRow(list, RowRect(menu, i, shift), menu.Rows[i], i == paneRow, Motion::SecondsOf(menu.Active), fonts);
        }
    }

    std::span<const Hint> MenuHints()
    {
        return HINTS;
    }
}
