#include "Ui/ConfirmDialog.h"

#include "Gs/Display.h"
#include "Gs/Font.h"
#include "Ui/Layout.h"
#include "Ui/Palette.h"
#include "Ui/RoundedRect.h"
#include "Ui/Widgets.h"

#include <algorithm>

namespace Ui
{
    namespace
    {
        constexpr Hint HINTS[] = {
            {"X", "Choose"},
            {"O", "Cancel"},
        };

        constexpr i32 BORDER = 1;
        constexpr i32 PANEL_WIDTH = 440;
        constexpr i32 PADDING_X = 20;
        constexpr i32 PADDING_Y = 18;
        constexpr i32 GAP = 12;
        constexpr i32 TITLE_HEIGHT = 24;

        // The text line is 1.4 times the font size of 16 pixels. The value is in tenths of a pixel.
        constexpr i32 TEXT_LINE_TENTHS = 224;

        constexpr i32 BUTTON_TOP_MARGIN = 4;
        constexpr i32 BUTTON_HEIGHT = 34;
        constexpr i32 BUTTON_MIN_WIDTH = 150;
        constexpr i32 BUTTON_PADDING_X = 16;
        constexpr i32 BUTTON_GAP = 12;

        constexpr i32 TEXT_WIDTH = PANEL_WIDTH - BORDER * 2 - PADDING_X * 2;

        // The dimmed area is the content area between the two bands. The colour is rgba(4,6,9,.74).
        constexpr Gs::Color DIM = {4, 6, 9, Alpha(0.74f)};

        // Returns the number of characters of the next line. A line ends at a space, or inside a word that is wider
        // than the line. The space at the end of a line is part of the line.
        usize LineLength(const Gs::Font& font, const std::string_view text)
        {
            usize lastSpace = 0;
            i32 width = 0;

            for (usize i = 0; i < text.size(); i++)
            {
                width += font.GlyphFor(text[i]).Advance;
                if (text[i] == ' ' && width <= TEXT_WIDTH) lastSpace = i + 1;
                if (width <= TEXT_WIDTH) continue;

                return lastSpace > 0 ? lastSpace : std::max<usize>(i, 1);
            }

            return text.size();
        }

        i32 LineCount(const Gs::Font& font, std::string_view text)
        {
            i32 count = 0;
            while (!text.empty())
            {
                text.remove_prefix(LineLength(font, text));
                count++;
            }

            return count;
        }

        i32 TextHeight(const i32 lines)
        {
            return (lines * TEXT_LINE_TENTHS + 5) / 10;
        }

        i32 ButtonWidth(const Gs::LoadedFont& font, const std::string_view label)
        {
            return std::max(BUTTON_MIN_WIDTH, Gs::MeasureText(*font.Data, label) + BUTTON_PADDING_X * 2);
        }

        Gs::Rect PanelRect(const ConfirmDialog& dialog, const Fonts& fonts)
        {
            const i32 lines = LineCount(*fonts.Body.Data, dialog.Text.View());
            const i32 textBlock = lines > 0 ? GAP + TextHeight(lines) : 0;
            const i32 height = BORDER * 2 + PADDING_Y * 2 + TITLE_HEIGHT + textBlock + GAP + BUTTON_TOP_MARGIN +
                               BUTTON_HEIGHT;
            const i32 areaHeight = Gs::FRAME_HEIGHT - Layout::BAND_HEIGHT * 2;

            return {(Gs::FRAME_WIDTH - PANEL_WIDTH) / 2, Layout::BAND_HEIGHT + (areaHeight - height) / 2, PANEL_WIDTH,
                    height};
        }

        void DrawTexts(Gs::DrawList& list, const Gs::Rect panel, const ConfirmDialog& dialog, const Fonts& fonts)
        {
            const i32 left = panel.X + BORDER + PADDING_X;
            const i32 titleTop = panel.Y + BORDER + PADDING_Y;
            const i32 textTop = titleTop + TITLE_HEIGHT + GAP;

            DrawTextFitted(list, fonts.Title, left, titleTop + TITLE_HEIGHT / 2, TEXT_WIDTH, dialog.Title.View(),
                           Palette::TEXT);

            std::string_view rest = dialog.Text.View();
            for (i32 line = 0; !rest.empty(); line++)
            {
                const usize length = LineLength(*fonts.Body.Data, rest);
                const std::string_view text = rest.substr(0, length);
                const i32 centreY = textTop + (line * TEXT_LINE_TENTHS + TEXT_LINE_TENTHS / 2) / 10;

                DrawTextMiddle(list, fonts.Body, left, centreY, text, Palette::TEXT);
                rest.remove_prefix(length);
            }
        }

        // Draws a button with its right edge at `right`. Returns its left edge.
        i32 DrawButton(Gs::DrawList& list, const i32 right, const i32 top, const std::string_view label,
                       const bool hasFocus, const Fonts& fonts)
        {
            const Gs::LoadedFont& font = hasFocus ? fonts.BodyStrong : fonts.Body;
            const i32 width = ButtonWidth(font, label);
            const Gs::Rect rect = {right - width, top, width, BUTTON_HEIGHT};

            if (hasFocus)
            {
                DrawRowPane(list, rect, RowLook::FOCUSED);
            }
            else
            {
                DrawRoundedFrame(list, rect, Palette::LINE);
            }

            const i32 textWidth = Gs::MeasureText(*font.Data, label);
            DrawTextMiddle(list, font, rect.X + (width - textWidth) / 2, top + BUTTON_HEIGHT / 2, label, Palette::TEXT);
            return rect.X;
        }

        void DrawButtons(Gs::DrawList& list, const Gs::Rect panel, const ConfirmDialog& dialog, const Fonts& fonts)
        {
            const i32 top = panel.Y + panel.Height - BORDER - PADDING_Y - BUTTON_HEIGHT;
            const i32 right = panel.X + panel.Width - BORDER - PADDING_X;

            const i32 declineLeft = DrawButton(list, right, top, dialog.DeclineLabel.View(), dialog.Focus == 1, fonts);
            DrawButton(list, declineLeft - BUTTON_GAP, top, dialog.AcceptLabel.View(), dialog.Focus == 0, fonts);
        }
    }

    void OpenConfirm(ConfirmDialog& dialog, const std::string_view title, const std::string_view text,
                     const std::string_view acceptLabel, const std::string_view declineLabel, const i32 timeoutFrames)
    {
        dialog.Title.Assign(title);
        dialog.Text.Assign(text);
        dialog.AcceptLabel.Assign(acceptLabel);
        dialog.DeclineLabel.Assign(declineLabel);
        dialog.Focus = 1;
        dialog.TimeoutFrames = timeoutFrames;
        dialog.IsOpen = true;
    }

    ConfirmChoice UpdateConfirm(ConfirmDialog& dialog, const Platform::PadState pad)
    {
        if (pad.WasPressed(Platform::Button::LEFT)) dialog.Focus = 0;
        if (pad.WasPressed(Platform::Button::RIGHT)) dialog.Focus = 1;

        if (pad.WasPressed(Platform::Button::CROSS))
        {
            dialog.IsOpen = false;
            return dialog.Focus == 0 ? ConfirmChoice::ACCEPT : ConfirmChoice::DECLINE;
        }

        const bool isTimedOut = dialog.TimeoutFrames > 0 && --dialog.TimeoutFrames == 0;

        if (pad.WasPressed(Platform::Button::CIRCLE) || isTimedOut)
        {
            dialog.IsOpen = false;
            return ConfirmChoice::DECLINE;
        }

        return ConfirmChoice::NONE;
    }

    void DrawConfirm(Gs::DrawList& list, const ConfirmDialog& dialog, const Fonts& fonts)
    {
        if (!dialog.IsOpen) return;

        const Gs::Rect panel = PanelRect(dialog, fonts);

        list.FillRect({0, Layout::BAND_HEIGHT, Gs::FRAME_WIDTH, Gs::FRAME_HEIGHT - Layout::BAND_HEIGHT * 2}, DIM);
        DrawPanelShadow(list, panel);
        DrawMetalPanel(list, panel);
        DrawTexts(list, panel, dialog, fonts);
        DrawButtons(list, panel, dialog, fonts);
    }

    std::span<const Hint> ConfirmHints()
    {
        return HINTS;
    }
}
