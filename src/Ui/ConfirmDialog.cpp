#include "Ui/ConfirmDialog.h"

#include "Core/Round.h"
#include "Gs/Display.h"
#include "Gs/Font.h"
#include "Ui/Layout.h"
#include "Ui/PanelRise.h"
#include "Ui/Palette.h"
#include "Ui/RoundedRect.h"
#include "Ui/Widgets.h"

#include <algorithm>
#include <cmath>

namespace Ui
{
    namespace
    {
        constexpr Hint HINTS[] = {
            {"X", "Choose"},
            {"O", "Cancel"},
        };

        constexpr i32 PANEL_RISE = 8;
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

        Gs::Rect ButtonRect(const Gs::LoadedFont& font, const i32 right, const i32 top, const std::string_view label)
        {
            const i32 width = ButtonWidth(font, label);

            return {right - width, top, width, BUTTON_HEIGHT};
        }

        void DrawButtonLabel(Gs::DrawList& list, const Gs::LoadedFont& font, const Gs::Rect rect,
                             const std::string_view label)
        {
            const i32 textWidth = Gs::MeasureText(*font.Data, label);

            DrawTextMiddle(list, font, rect.X + (rect.Width - textWidth) / 2, rect.Y + BUTTON_HEIGHT / 2, label,
                           Palette::TEXT);
        }

        Gs::Rect Between(const Gs::Rect first, const Gs::Rect second, const float position)
        {
            const auto mix = [position](const i32 from, const i32 to)
            {
                return from + Core::RoundToInt(static_cast<float>(to - from) * position);
            };

            return {mix(first.X, second.X), mix(first.Y, second.Y), mix(first.Width, second.Width),
                    mix(first.Height, second.Height)};
        }

        void DrawButtons(Gs::DrawList& list, const Gs::Rect panel, const ConfirmDialog& dialog, const Fonts& fonts)
        {
            const i32 top = panel.Y + panel.Height - BORDER - PADDING_Y - BUTTON_HEIGHT;
            const i32 right = panel.X + panel.Width - BORDER - PADDING_X;

            const float position = Motion::ValueOf(dialog.FocusPosition)[0];
            const bool isDeclineNear = position >= 0.5f;
            const std::string_view declineLabel = dialog.DeclineLabel.View();
            const std::string_view acceptLabel = dialog.AcceptLabel.View();

            const Gs::LoadedFont& declineFont = isDeclineNear ? fonts.BodyStrong : fonts.Body;
            const Gs::LoadedFont& acceptFont = isDeclineNear ? fonts.Body : fonts.BodyStrong;
            const Gs::Rect decline = ButtonRect(fonts.BodyStrong, right, top, declineLabel);
            const Gs::Rect accept = ButtonRect(fonts.BodyStrong, decline.X - BUTTON_GAP, top, acceptLabel);

            if (!isDeclineNear) DrawRoundedFrame(list, decline, Palette::LINE);
            if (isDeclineNear) DrawRoundedFrame(list, accept, Palette::LINE);

            DrawRowPane(list, Between(accept, decline, position), RowLook::FOCUSED);
            DrawButtonLabel(list, declineFont, decline, declineLabel);
            DrawButtonLabel(list, acceptFont, accept, acceptLabel);
        }
    }

    void OpenConfirm(ConfirmDialog& dialog, const std::string_view title, const std::string_view text,
                     const std::string_view acceptLabel, const std::string_view declineLabel, const float timeoutSeconds)
    {
        dialog.Title.Assign(title);
        dialog.Text.Assign(text);
        dialog.AcceptLabel.Assign(acceptLabel);
        dialog.DeclineLabel.Assign(declineLabel);
        dialog.Focus = 1;
        dialog.TimeoutSeconds = timeoutSeconds;
        Motion::RestartWall(dialog.Timeout);
        Motion::Settle(dialog.FocusPosition, Motion::Values<1>{1.0f});
        dialog.IsOpen = true;
        StartRise(dialog.Rise);
    }

    namespace
    {
        void Close(ConfirmDialog& dialog)
        {
            dialog.IsOpen = false;
            StartSink(dialog.Rise);
        }
    }

    ConfirmChoice UpdateConfirm(ConfirmDialog& dialog, const Platform::PadState pad)
    {
        if (pad.WasPressed(Platform::Button::LEFT)) dialog.Focus = 0;
        if (pad.WasPressed(Platform::Button::RIGHT)) dialog.Focus = 1;

        Motion::Start(dialog.FocusPosition, Motion::Token::FOCUS_GLIDE,
                      Motion::Values<1>{static_cast<float>(dialog.Focus)});

        if (pad.WasPressed(Platform::Button::CROSS))
        {
            Close(dialog);
            return dialog.Focus == 0 ? ConfirmChoice::ACCEPT : ConfirmChoice::DECLINE;
        }

        const bool isTimedOut = dialog.TimeoutSeconds > 0.0f && Motion::SecondsOf(dialog.Timeout) >= dialog.TimeoutSeconds;

        if (pad.WasPressed(Platform::Button::CIRCLE) || isTimedOut)
        {
            Close(dialog);
            return ConfirmChoice::DECLINE;
        }

        return ConfirmChoice::NONE;
    }

    void DrawConfirm(Gs::DrawList& list, const ConfirmDialog& dialog, const Fonts& fonts)
    {
        if (!IsPanelDrawn(dialog.IsOpen, dialog.Rise)) return;

        Gs::Rect panel = PanelRect(dialog, fonts);
        panel.Y += RiseOffset(dialog.Rise, PANEL_RISE);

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
