#include "Ui/TextEntry.h"

#include "Gs/Display.h"
#include "Gs/Font.h"
#include "Ui/Layout.h"
#include "Ui/Palette.h"
#include "Ui/Widgets.h"

#include <algorithm>
#include <array>
#include <cstdio>

namespace Ui
{
    namespace
    {
        constexpr Hint HINTS[] = {
            {"X", "Type"},
            {"S", "Delete"},
            {"T", "Space"},
            {"O", "Cancel"},
        };

        constexpr std::string_view SHIFT_BUTTONS[] = {"L2"};
        constexpr std::string_view SYMBOL_BUTTONS[] = {"L3"};
        constexpr std::string_view DONE_BUTTONS[] = {"START", "R2"};
        constexpr BadgeHint MORE_HINTS[] = {{SYMBOL_BUTTONS, "Symbols"}, {DONE_BUTTONS, "Done"}};

        enum class Function : u8
        {
            SHIFT,
            SYMBOLS,
            SPACE,
            LEFT,
            RIGHT,
            DELETE,
            DONE,
            COUNT,
        };

        static_assert(static_cast<i32>(Function::COUNT) == FUNCTION_COUNT);

        constexpr i32 BORDER = 1;
        constexpr i32 PANEL_WIDTH = 440;
        constexpr i32 PADDING_X = 20;
        constexpr i32 PADDING_Y = 18;
        constexpr i32 GAP = 12;
        constexpr i32 TITLE_HEIGHT = 24;
        constexpr i32 FIELD_HEIGHT = 34;
        constexpr i32 FIELD_PADDING_X = 10;
        constexpr i32 COUNTER_WIDTH = 56;
        constexpr i32 CARET_WIDTH = 2;
        constexpr i32 CARET_HEIGHT = 18;
        constexpr i32 KEY_WIDTH = 36;
        constexpr i32 KEY_HEIGHT = 28;
        constexpr i32 KEY_GAP = 4;

        constexpr i32 GRID_WIDTH = GRID_COLUMNS * KEY_WIDTH + (GRID_COLUMNS - 1) * KEY_GAP;
        constexpr i32 INNER_WIDTH = PANEL_WIDTH - BORDER * 2 - PADDING_X * 2;
        constexpr i32 FUNCTION_WIDTH = (GRID_WIDTH - (FUNCTION_COUNT - 1) * KEY_GAP) / FUNCTION_COUNT;
        constexpr i32 KEYS_HEIGHT = (GRID_ROWS + 1) * KEY_HEIGHT + GRID_ROWS * KEY_GAP;
        constexpr i32 PANEL_HEIGHT =
            BORDER * 2 + PADDING_Y * 2 + TITLE_HEIGHT + GAP + FIELD_HEIGHT + GAP + KEYS_HEIGHT;

        // The dimmed area is the content area between the two bands. The colour is rgba(4,6,9,.74).
        constexpr Gs::Color DIM = {4, 6, 9, Alpha(0.74f)};

        Gs::Rect PanelRect()
        {
            const i32 areaHeight = Gs::FRAME_HEIGHT - Layout::BAND_HEIGHT * 2;

            return {(Gs::FRAME_WIDTH - PANEL_WIDTH) / 2, Layout::BAND_HEIGHT + (areaHeight - PANEL_HEIGHT) / 2,
                    PANEL_WIDTH, PANEL_HEIGHT};
        }

        i32 InnerLeft(const Gs::Rect panel)
        {
            return panel.X + BORDER + PADDING_X;
        }

        Gs::Rect FieldRect(const Gs::Rect panel)
        {
            return {InnerLeft(panel), panel.Y + BORDER + PADDING_Y + TITLE_HEIGHT + GAP, INNER_WIDTH, FIELD_HEIGHT};
        }

        Gs::Rect KeyRect(const Gs::Rect panel, const i32 row, const i32 column)
        {
            const i32 gridLeft = InnerLeft(panel) + (INNER_WIDTH - GRID_WIDTH) / 2;
            const i32 top = FieldRect(panel).Y + FIELD_HEIGHT + GAP + row * (KEY_HEIGHT + KEY_GAP);

            if (row == FUNCTION_ROW)
            {
                return {gridLeft + column * (FUNCTION_WIDTH + KEY_GAP), top, FUNCTION_WIDTH, KEY_HEIGHT};
            }

            return {gridLeft + column * (KEY_WIDTH + KEY_GAP), top, KEY_WIDTH, KEY_HEIGHT};
        }

        bool IsLetterPage(const KeyPage page)
        {
            return page != KeyPage::SYMBOLS;
        }

        const char* LabelOf(const TextEntry& entry, const Function function)
        {
            switch (function)
            {
                case Function::SHIFT: return "Shift";
                case Function::SYMBOLS: return IsLetterPage(entry.Page) ? "123" : "abc";
                case Function::SPACE: return "Space";
                case Function::LEFT: return "<";
                case Function::RIGHT: return ">";
                case Function::DELETE: return "Del";
                case Function::DONE: return "Done";
                case Function::COUNT: break;
            }

            return "";
        }

        const char* ComplaintOf(const TextEntry& entry)
        {
            return entry.Check == nullptr ? nullptr : entry.Check(entry.Text.View());
        }

        void ToggleShift(TextEntry& entry)
        {
            if (entry.Page == KeyPage::SYMBOLS) return;

            entry.Page = entry.Page == KeyPage::LOWER ? KeyPage::UPPER : KeyPage::LOWER;
        }

        void ToggleSymbols(TextEntry& entry)
        {
            entry.Page = IsLetterPage(entry.Page) ? KeyPage::SYMBOLS : KeyPage::LOWER;

            const KeyFocus settled = SettleKeyFocus(entry.Page, {entry.Row, entry.Column});

            entry.Row = settled.Row;
            entry.Column = settled.Column;
        }

        void Type(TextEntry& entry, const char character)
        {
            if (character != ' ') (void)entry.Text.Insert(std::string_view(&character, 1), entry.Accepts);
        }

        // Returns `ACCEPTED` if the function ends the entry.
        EntryResult PressFunction(TextEntry& entry, const Function function)
        {
            if (function == Function::SHIFT) ToggleShift(entry);
            if (function == Function::SYMBOLS) ToggleSymbols(entry);
            if (function == Function::SPACE) (void)entry.Text.Insert(" ", entry.Accepts);
            if (function == Function::LEFT) entry.Text.MoveCursor(-1);
            if (function == Function::RIGHT) entry.Text.MoveCursor(1);
            if (function == Function::DELETE) entry.Text.Backspace();

            const bool isDone = function == Function::DONE && ComplaintOf(entry) == nullptr;
            return isDone ? EntryResult::ACCEPTED : EntryResult::NONE;
        }

        EntryResult PressFocusedKey(TextEntry& entry)
        {
            if (entry.Row == FUNCTION_ROW) return PressFunction(entry, static_cast<Function>(entry.Column));

            Type(entry, KeyAt(entry.Page, entry.Row, entry.Column));
            return EntryResult::NONE;
        }

        void MoveFocus(TextEntry& entry, const Platform::PadState pad)
        {
            const i32 stepRow = (pad.DidRepeat(Platform::Button::DOWN) ? 1 : 0) - (pad.DidRepeat(Platform::Button::UP) ? 1 : 0);
            const i32 stepColumn =
                (pad.DidRepeat(Platform::Button::RIGHT) ? 1 : 0) - (pad.DidRepeat(Platform::Button::LEFT) ? 1 : 0);

            const KeyFocus moved = MoveKeyFocus(entry.Page, {entry.Row, entry.Column}, stepRow, stepColumn);

            entry.Row = moved.Row;
            entry.Column = moved.Column;
        }

        void DrawKey(Gs::DrawList& list, const Gs::Rect rect, const std::string_view label, const bool isFocus,
                     const bool isActive, const Fonts& fonts)
        {
            const Gs::LoadedFont& font = isFocus ? fonts.BodyStrong : fonts.Body;
            const RowLook look = isFocus ? RowLook::FOCUSED : (isActive ? RowLook::SELECTED : RowLook::FAINT);
            const i32 width = Gs::MeasureText(*font.Data, label);

            DrawRowPane(list, rect, look);
            DrawTextMiddle(list, font, rect.X + (rect.Width - width) / 2, rect.Y + rect.Height / 2, label, Palette::TEXT);
        }

        void DrawGridKeys(Gs::DrawList& list, const Gs::Rect panel, const TextEntry& entry, const Fonts& fonts)
        {
            for (i32 row = 0; row < GRID_ROWS; row++)
            {
                for (i32 column = 0; column < GRID_COLUMNS; column++)
                {
                    const char character = KeyAt(entry.Page, row, column);
                    if (character == ' ') continue;

                    const bool isFocus = entry.Row == row && entry.Column == column;

                    DrawKey(list, KeyRect(panel, row, column), std::string_view(&character, 1), isFocus, false, fonts);
                }
            }
        }

        void DrawFunctionKeys(Gs::DrawList& list, const Gs::Rect panel, const TextEntry& entry, const Fonts& fonts)
        {
            for (i32 column = 0; column < FUNCTION_COUNT; column++)
            {
                const Function function = static_cast<Function>(column);
                const bool isFocus = entry.Row == FUNCTION_ROW && entry.Column == column;
                const bool isActive = (function == Function::SHIFT && entry.Page == KeyPage::UPPER) ||
                                      (function == Function::SYMBOLS && entry.Page == KeyPage::SYMBOLS);

                DrawKey(list, KeyRect(panel, FUNCTION_ROW, column), LabelOf(entry, function), isFocus, isActive, fonts);
            }
        }

        // The first character that the field shows, so that the cursor is inside the field.
        usize FirstShownOf(const TextEntry& entry, const Gs::Font& font, const i32 width)
        {
            const std::string_view text = entry.Text.View();
            usize first = 0;

            while (first < entry.Text.Cursor() &&
                   Gs::MeasureText(font, text.substr(first, entry.Text.Cursor() - first)) > width)
            {
                first++;
            }

            return first;
        }

        void DrawField(Gs::DrawList& list, const Gs::Rect panel, const TextEntry& entry, const Fonts& fonts)
        {
            const Gs::Rect field = FieldRect(panel);
            const i32 centreY = field.Y + field.Height / 2;
            const i32 textLeft = field.X + FIELD_PADDING_X;
            const i32 textWidth = field.Width - FIELD_PADDING_X * 2 - COUNTER_WIDTH - CARET_WIDTH;

            const usize first = FirstShownOf(entry, *fonts.Body.Data, textWidth);
            const std::string_view shown = entry.Text.View().substr(first);
            const i32 caretX = textLeft + Gs::MeasureText(*fonts.Body.Data, shown.substr(0, entry.Text.Cursor() - first));

            char counter[16];
            std::snprintf(counter, sizeof(counter), "%u/%u", static_cast<unsigned>(entry.Text.Size()),
                          static_cast<unsigned>(entry.Text.Limit()));

            DrawRowPane(list, field, RowLook::GLASS);
            DrawTextFitted(list, fonts.Body, textLeft, centreY, textWidth, shown, Palette::TEXT);
            list.FillRect({caretX, centreY - CARET_HEIGHT / 2, CARET_WIDTH, CARET_HEIGHT}, Palette::FOCUS);
            DrawTextRight(list, fonts.Detail, field.X + field.Width - FIELD_PADDING_X, centreY, counter, Palette::DIM);
        }

        void DrawTitle(Gs::DrawList& list, const Gs::Rect panel, const TextEntry& entry, const Fonts& fonts)
        {
            const i32 centreY = panel.Y + BORDER + PADDING_Y + TITLE_HEIGHT / 2;
            const i32 left = InnerLeft(panel);

            DrawTextFitted(list, fonts.Title, left, centreY, INNER_WIDTH / 2, entry.Title.View(), Palette::TEXT);

            const char* const complaint = ComplaintOf(entry);
            if (complaint != nullptr) DrawTextRight(list, fonts.Body, left + INNER_WIDTH, centreY, complaint, Palette::DIM);
        }
    }

    void OpenEntry(TextEntry& entry, const std::string_view title, const std::string_view initial, const usize limit,
                   bool (*accepts)(char), const char* (*check)(std::string_view text))
    {
        entry.Title.Assign(title);
        entry.Accepts = accepts;
        entry.Check = check;
        entry.Text.Reset(initial, limit);
        entry.Page = KeyPage::LOWER;
        entry.Row = 1;
        entry.Column = 0;
        entry.IsOpen = true;
    }

    EntryResult UpdateEntry(TextEntry& entry, const Platform::PadState pad)
    {
        if (pad.WasPressed(Platform::Button::CIRCLE))
        {
            entry.IsOpen = false;
            return EntryResult::CANCELLED;
        }

        if ((pad.WasPressed(Platform::Button::START) || pad.WasPressed(Platform::Button::R2)) && ComplaintOf(entry) == nullptr)
        {
            entry.IsOpen = false;
            return EntryResult::ACCEPTED;
        }

        if (pad.DidRepeat(Platform::Button::TRIANGLE)) (void)entry.Text.Insert(" ", entry.Accepts);
        if (pad.DidRepeat(Platform::Button::SQUARE)) entry.Text.Backspace();
        if (pad.DidRepeat(Platform::Button::L1)) entry.Text.MoveCursor(-1);
        if (pad.DidRepeat(Platform::Button::R1)) entry.Text.MoveCursor(1);
        if (pad.WasPressed(Platform::Button::L2)) ToggleShift(entry);
        if (pad.WasPressed(Platform::Button::L3)) ToggleSymbols(entry);

        MoveFocus(entry, pad);

        if (!pad.WasPressed(Platform::Button::CROSS)) return EntryResult::NONE;

        const EntryResult result = PressFocusedKey(entry);
        entry.IsOpen = result == EntryResult::NONE;
        return result;
    }

    void DrawEntry(Gs::DrawList& list, const TextEntry& entry, const Fonts& fonts)
    {
        if (!entry.IsOpen) return;

        const Gs::Rect panel = PanelRect();

        list.FillRect({0, Layout::BAND_HEIGHT, Gs::FRAME_WIDTH, Gs::FRAME_HEIGHT - Layout::BAND_HEIGHT * 2}, DIM);
        DrawPanelShadow(list, panel);
        DrawMetalPanel(list, panel);
        DrawTitle(list, panel, entry, fonts);
        DrawField(list, panel, entry, fonts);
        DrawGridKeys(list, panel, entry, fonts);
        DrawFunctionKeys(list, panel, entry, fonts);
    }

    Strip EntryStrip()
    {
        return {HINTS, {SHIFT_BUTTONS, "Shift"}, false, MORE_HINTS};
    }
}
