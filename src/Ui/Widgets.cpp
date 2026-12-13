#include "Ui/Widgets.h"

#include "Motion/Activity.h"
#include "Motion/Loop.h"
#include "Ui/Palette.h"
#include "Ui/RoundedRect.h"

#include <algorithm>
#include <cmath>

namespace Ui
{
    namespace
    {
        constexpr std::string_view ELLIPSIS = "...";

        constexpr i32 BORDER = 1;

        constexpr i32 BADGE_PADDING_X = 7;

        constexpr i32 CHIP_HEIGHT = 26;
        constexpr i32 CHIP_PADDING_X = 12;

        constexpr i32 MARQUEE_GAP_PIXELS = 48;

        constexpr i32 LIT_PANE_BAND = 5;
        constexpr float LIT_PANE_LIGHT = 0.2f;
        constexpr float LIT_PANE_SHADE = 0.22f;
        constexpr float LIT_PANE_EDGE_LIGHT = 0.25f;

        constexpr i32 METAL_PANEL_LIGHT_ROWS = 4;
        constexpr float METAL_PANEL_LIGHT = 0.16f;
        constexpr i32 METAL_PANEL_SHADE_ROWS = 7;
        constexpr float METAL_PANEL_SHADE = 0.32f;

        // The CSS shadow `-14px 0 24px rgba(0,0,0,.45)` has its darkness spread to the left of the panel. The ramp has
        // the same total darkness: 0.45 times 12 times 1.227 is 6.63, and a ramp of 24 pixels from 0 to the peak has
        // the area 12 times the peak, thus the peak is 0.55.
        constexpr i32 SHADOW_SHIFT = 14;
        constexpr i32 SHADOW_BLUR = 24;
        constexpr float SHADOW_PEAK = 0.45f;

        // The CSS dashed border of 1.5 pixels has dashes of 3 border widths and gaps of 2 border widths.
        constexpr float DASH_LENGTH = 4.5f;
        constexpr float DASH_GAP = 3.0f;

        constexpr i32 STATE_GLYPH_SIZE = 8;
        constexpr i32 STATE_DASH_HEIGHT = 2;
        constexpr i32 MARK_BOX_SIZE = 10;

        // The CSS box has a border of 1.5 pixels. The line is drawn 1 pixel wide on the middle of the border.
        constexpr float SPINNER_FRAME_WIDTH = 1.5f;
        constexpr float TURN_RADIANS = 6.2831853f;

        // The gradients of a box. Both start inside the frame of the box and fade in the direction of the box.
        struct Gradients
        {
            // White at the top of the padding box, fading to nothing in `HighlightRows` rows.
            float HighlightOpacity;
            i32 HighlightRows;

            // Black at the bottom of the padding box, fading in over `ShadeRows` rows.
            float ShadeOpacity;
            i32 ShadeRows;
        };

        void FillRow(Gs::DrawList& list, const Gs::Rect rect, const i32 row, const Gs::Color color, const Corners corners)
        {
            if (corners == Corners::ROUND)
            {
                FillRoundedRow(list, rect, row, color);
                return;
            }

            list.FillRect({rect.X, rect.Y + row, rect.Width, 1}, color);
        }

        // The CSS gradient image has the size of the padding box and repeats. Row `row` of the box shows the row
        // `row - 1` of the image, thus the top row of the frame shows the last row and the bottom row of the frame shows
        // the first row.
        void DrawGradientRows(Gs::DrawList& list, const Gs::Rect rect, const Gradients& gradients, const Corners corners)
        {
            const i32 imageRows = rect.Height - BORDER * 2;
            const float highlightRows = static_cast<float>(gradients.HighlightRows);
            const float shadeRows = static_cast<float>(gradients.ShadeRows);
            const float shadeStart = static_cast<float>(imageRows) - shadeRows;

            for (i32 row = 0; row < rect.Height; row++)
            {
                const i32 imageRow = (row - BORDER + imageRows) % imageRows;
                const float middle = static_cast<float>(imageRow) + 0.5f;

                if (middle < highlightRows)
                {
                    const float opacity = gradients.HighlightOpacity * (1.0f - middle / highlightRows);

                    if (Alpha(opacity) != 0) FillRow(list, rect, row, White(opacity), corners);
                }

                if (shadeRows > 0.0f && middle > shadeStart)
                {
                    const float opacity = gradients.ShadeOpacity * (middle - shadeStart) / shadeRows;

                    if (Alpha(opacity) != 0) FillRow(list, rect, row, Black(opacity), corners);
                }
            }
        }

        void FillBox(Gs::DrawList& list, const Gs::Rect rect, const Gs::Color color, const Corners corners)
        {
            if (corners == Corners::ROUND)
            {
                FillRounded(list, rect, color);
                return;
            }

            list.FillRect(rect, color);
        }

        // A frame that is 1 pixel thick with square corners.
        void DrawSquareFrame(Gs::DrawList& list, const Gs::Rect rect, const Gs::Color color)
        {
            list.FillRect({rect.X, rect.Y, rect.Width, BORDER}, color);
            list.FillRect({rect.X, rect.Y + rect.Height - BORDER, rect.Width, BORDER}, color);
            list.FillRect({rect.X, rect.Y + BORDER, BORDER, rect.Height - BORDER * 2}, color);
            list.FillRect({rect.X + rect.Width - BORDER, rect.Y + BORDER, BORDER, rect.Height - BORDER * 2}, color);
        }

        // A dashed line of 1 pixel. The first and the last dash touch the ends.
        void DrawDashedLine(Gs::DrawList& list, const Gs::Rect rect, const Gs::Color color)
        {
            const bool isHorizontal = rect.Width >= rect.Height;
            const float length = static_cast<float>(isHorizontal ? rect.Width : rect.Height);
            const i32 count =
                std::max(2, static_cast<i32>(std::lround((length + DASH_GAP) / (DASH_LENGTH + DASH_GAP))));
            const float gap = (length - static_cast<float>(count) * DASH_LENGTH) / static_cast<float>(count - 1);

            for (i32 i = 0; i < count; i++)
            {
                const float start = static_cast<float>(i) * (DASH_LENGTH + gap);
                const i32 from = static_cast<i32>(std::lround(start));
                const i32 to = static_cast<i32>(std::lround(start + DASH_LENGTH));

                if (isHorizontal)
                {
                    list.FillRect({rect.X + from, rect.Y, to - from, rect.Height}, color);
                }
                else
                {
                    list.FillRect({rect.X, rect.Y + from, rect.Width, to - from}, color);
                }
            }
        }

        // Returns the number of characters that fit in `maxWidth`.
        usize CountFitting(const Gs::Font& font, const std::string_view text, const i32 maxWidth)
        {
            i32 width = 0;
            for (usize i = 0; i < text.size(); i++)
            {
                width += font.GlyphFor(text[i]).Advance;
                if (width > maxWidth) return i;
            }

            return text.size();
        }
    }

    i32 DrawTextMiddle(Gs::DrawList& list, const Gs::LoadedFont& font, const i32 x, const i32 centreY,
                       const std::string_view text, const Gs::Color color)
    {
        list.DrawText(font, x, centreY - font.Data->LineHeight / 2, text, color);
        return Gs::MeasureText(*font.Data, text);
    }

    i32 DrawTextRight(Gs::DrawList& list, const Gs::LoadedFont& font, const i32 right, const i32 centreY,
                      const std::string_view text, const Gs::Color color)
    {
        const i32 width = Gs::MeasureText(*font.Data, text);
        DrawTextMiddle(list, font, right - width, centreY, text, color);
        return width;
    }

    i32 DrawTextFitted(Gs::DrawList& list, const Gs::LoadedFont& font, const i32 x, const i32 centreY,
                       const i32 maxWidth, const std::string_view text, const Gs::Color color)
    {
        if (Gs::MeasureText(*font.Data, text) <= maxWidth) return DrawTextMiddle(list, font, x, centreY, text, color);

        const i32 ellipsisWidth = Gs::MeasureText(*font.Data, ELLIPSIS);
        const usize count = CountFitting(*font.Data, text, maxWidth - ellipsisWidth);
        const i32 width = DrawTextMiddle(list, font, x, centreY, text.substr(0, count), color);

        return width + DrawTextMiddle(list, font, x + width, centreY, ELLIPSIS, color);
    }

    i32 DrawTextFittedCentred(Gs::DrawList& list, const Gs::LoadedFont& font, const i32 centreX, const i32 centreY,
                              const i32 maxWidth, const std::string_view text, const Gs::Color color)
    {
        const i32 width = std::min(Gs::MeasureText(*font.Data, text), maxWidth);

        return DrawTextFitted(list, font, centreX - width / 2, centreY, maxWidth, text, color);
    }

    i32 MarqueeOffset(const float seconds, const i32 textWidth, const i32 maxWidth)
    {
        if (textWidth <= maxWidth) return 0;

        const float travelSeconds =
            static_cast<float>(textWidth + MARQUEE_GAP_PIXELS) / Motion::Token::MARQUEE_PIXELS_PER_SECOND;
        const float phase = std::fmod(seconds, Motion::Token::MARQUEE_HOLD_SECONDS + travelSeconds);
        const float moving = std::max(0.0f, phase - Motion::Token::MARQUEE_HOLD_SECONDS);

        return static_cast<i32>(moving * Motion::Token::MARQUEE_PIXELS_PER_SECOND);
    }

    i32 DrawTextMarquee(Gs::DrawList& list, const Gs::LoadedFont& font, const i32 x, const i32 centreY,
                        const i32 maxWidth, const std::string_view text, const Gs::Color color, const float seconds)
    {
        const i32 textWidth = Gs::MeasureText(*font.Data, text);
        if (textWidth <= maxWidth) return DrawTextMiddle(list, font, x, centreY, text, color);

        Motion::NoteMoving();

        const i32 first = x - MarqueeOffset(seconds, textWidth, maxWidth);

        list.SetClip({x, 0, maxWidth, Gs::FRAME_HEIGHT});
        DrawTextMiddle(list, font, first, centreY, text, color);
        DrawTextMiddle(list, font, first + textWidth + MARQUEE_GAP_PIXELS, centreY, text, color);
        list.ClearClip();

        return maxWidth;
    }

    i32 DrawTextMarqueeCentred(Gs::DrawList& list, const Gs::LoadedFont& font, const i32 centreX, const i32 centreY,
                               const i32 maxWidth, const std::string_view text, const Gs::Color color, const float seconds)
    {
        const i32 width = std::min(Gs::MeasureText(*font.Data, text), maxWidth);

        return DrawTextMarquee(list, font, centreX - width / 2, centreY, maxWidth, text, color, seconds);
    }

    void DrawGlass(Gs::DrawList& list, const Gs::Rect rect, const Gs::Color fill, const float highlight,
                   const i32 highlightHeight, const Corners corners)
    {
        FillBox(list, rect, fill, corners);
        DrawGradientRows(list, rect, {highlight, highlightHeight, 0.0f, 0}, corners);
    }

    void DrawLitPane(Gs::DrawList& list, const Gs::Rect rect)
    {
        FillRounded(list, rect, Palette::GLASS);
        DrawGradientRows(list, rect, {LIT_PANE_LIGHT, LIT_PANE_BAND, LIT_PANE_SHADE, LIT_PANE_BAND}, Corners::ROUND);

        DrawRoundedFrame(list, rect, Palette::FOCUS, Palette::LINE);
        FillRoundedInnerRow(list, rect, BORDER, White(LIT_PANE_EDGE_LIGHT));
    }

    void DrawMetalPanel(Gs::DrawList& list, const Gs::Rect rect)
    {
        FillRounded(list, rect, Palette::METAL);
        DrawGradientRows(list, rect,
                         {METAL_PANEL_LIGHT, METAL_PANEL_LIGHT_ROWS, METAL_PANEL_SHADE, METAL_PANEL_SHADE_ROWS},
                         Corners::ROUND);
        DrawRoundedFrame(list, rect, Palette::FOCUS, Palette::LINE);
    }

    void DrawPanelShadow(Gs::DrawList& list, const Gs::Rect rect)
    {
        const Gs::Color none = Black(0.0f);
        const Gs::Color peak = Black(SHADOW_PEAK);

        const i32 blur = std::min({SHADOW_BLUR, rect.Width / 2, rect.Height / 2});
        const i32 fade = 2 * blur;
        const i32 left = rect.X - SHADOW_SHIFT - blur;
        const i32 top = rect.Y - blur;
        const i32 innerWidth = rect.Width - fade;
        const i32 innerHeight = rect.Height - fade;
        const i32 right = left + fade + innerWidth;
        const i32 bottom = top + fade + innerHeight;

        list.FillQuad({left, top, fade, fade}, none, none, none, peak);
        list.FillQuad({left + fade, top, innerWidth, fade}, none, none, peak, peak);
        list.FillQuad({right, top, fade, fade}, none, none, peak, none);

        list.FillQuad({left, top + fade, fade, innerHeight}, none, peak, none, peak);
        list.FillQuad({right, top + fade, fade, innerHeight}, peak, none, peak, none);

        list.FillQuad({left, bottom, fade, fade}, none, peak, none, none);
        list.FillQuad({left + fade, bottom, innerWidth, fade}, peak, peak, none, none);
        list.FillQuad({right, bottom, fade, fade}, peak, none, none, none);
    }

    void DrawDashedFrame(Gs::DrawList& list, const Gs::Rect rect, const Gs::Color color)
    {
        DrawDashedLine(list, {rect.X, rect.Y, rect.Width, BORDER}, color);
        DrawDashedLine(list, {rect.X, rect.Y + rect.Height - BORDER, rect.Width, BORDER}, color);
        DrawDashedLine(list, {rect.X, rect.Y, BORDER, rect.Height}, color);
        DrawDashedLine(list, {rect.X + rect.Width - BORDER, rect.Y, BORDER, rect.Height}, color);
    }

    void DrawRowPane(Gs::DrawList& list, const Gs::Rect rect, const RowLook look)
    {
        if (look == RowLook::PLAIN) return;

        if (look == RowLook::FAINT)
        {
            FillRounded(list, rect, White(0.03f));
            return;
        }

        if (look == RowLook::GLASS)
        {
            DrawGlass(list, rect, Palette::GLASS, 0.09f, 3);
            return;
        }

        if (look == RowLook::SOLID)
        {
            FillRounded(list, rect, Palette::FOCUS);
            return;
        }

        DrawGlass(list, rect, Palette::GLASS_LIT, 0.16f, 4);

        if (look == RowLook::FOCUSED) DrawRoundedFrame(list, rect, Palette::FOCUS);
    }

    void DrawTitleSweep(Gs::DrawList& list, const Gs::Rect pane)
    {
        constexpr float WIDTH = 90.0f;
        constexpr float FROM = -140.0f;
        constexpr float TO = 420.0f;
        constexpr float DESIGN_PANE_WIDTH = 440.0f;
        constexpr float PEAK = 0.07f * 128.0f;

        const float progress = Motion::PhaseOf(Motion::Token::SWEEP);
        const float scale = static_cast<float>(pane.Width) / DESIGN_PANE_WIDTH;
        const float width = WIDTH * scale;
        const float innerLeft = static_cast<float>(pane.X + BORDER);
        const float left = innerLeft + (FROM + (TO - FROM) * progress) * scale;
        if (left + width <= innerLeft) return;

        const float middle = left + width / 2.0f;
        const float top = static_cast<float>(pane.Y + BORDER);
        const float bottom = static_cast<float>(pane.Y + pane.Height - BORDER);

        const Gs::ClipBox inside = {innerLeft, top, static_cast<float>(pane.X + pane.Width - BORDER), bottom};
        const Gs::AlphaVertex rising[] = {{left, top, 0.0f}, {middle, top, PEAK}, {middle, bottom, PEAK}, {left, bottom, 0.0f}};
        const Gs::AlphaVertex falling[] = {{middle, top, PEAK},
                                           {middle + width / 2.0f, top, 0.0f},
                                           {middle + width / 2.0f, bottom, 0.0f},
                                           {middle, bottom, PEAK}};

        list.FillAlphaPolygon({0xFF, 0xFF, 0xFF}, rising, inside);
        list.FillAlphaPolygon({0xFF, 0xFF, 0xFF}, falling, inside);
    }

    i32 DrawPathLink(Gs::DrawList& list, const i32 x, const i32 centreY)
    {
        list.FillRect({x, centreY, PATH_LINK_WIDTH, 1}, Palette::DIM);
        return PATH_LINK_WIDTH;
    }

    void DrawUnderline(Gs::DrawList& list, const i32 x, const i32 y, const i32 width)
    {
        list.FillRect({x, y, width, UNDERLINE_HEIGHT}, Palette::FOCUS);
    }

    i32 MeasureBadge(const Gs::LoadedFont& font, const std::string_view text, const BadgeShape shape)
    {
        const i32 inset = BORDER + BADGE_PADDING_X;

        return std::max(Gs::MeasureText(*font.Data, text) + inset * 2, shape.MinWidth);
    }

    i32 DrawBadge(Gs::DrawList& list, const Gs::LoadedFont& font, const i32 x, const i32 centreY,
                  const std::string_view text, const Gs::Color color, const BadgeShape shape)
    {
        const i32 textWidth = Gs::MeasureText(*font.Data, text);
        const i32 width = MeasureBadge(font, text, shape);
        const i32 height = font.Data->LineHeight + (BORDER + shape.PaddingY) * 2;

        DrawRoundedFrame(list, {x, centreY - height / 2, width, height}, color);
        DrawTextMiddle(list, font, x + (width - textWidth) / 2, centreY, text, color);
        return width;
    }

    i32 DrawChip(Gs::DrawList& list, const Gs::LoadedFont& font, const i32 x, const i32 centreY,
                 const std::string_view text, const bool isCurrent)
    {
        const i32 width = Gs::MeasureText(*font.Data, text) + CHIP_PADDING_X * 2;
        const Gs::Rect rect = {x, centreY - CHIP_HEIGHT / 2, width, CHIP_HEIGHT};

        if (isCurrent)
        {
            FillRounded(list, rect, Palette::FOCUS);
        }
        else
        {
            DrawRoundedFrame(list, rect, Palette::LINE);
        }

        DrawTextMiddle(list, font, x + CHIP_PADDING_X, centreY, text, isCurrent ? Palette::INK : Palette::TEXT);
        return width;
    }

    void DrawStateGlyph(Gs::DrawList& list, const i32 x, const i32 centreY, const bool isReady)
    {
        if (isReady)
        {
            list.FillRect({x, centreY - STATE_GLYPH_SIZE / 2, STATE_GLYPH_SIZE, STATE_GLYPH_SIZE}, Palette::FOCUS);
            return;
        }

        list.FillRect({x, centreY - STATE_DASH_HEIGHT / 2, STATE_GLYPH_SIZE, STATE_DASH_HEIGHT}, Palette::DIM);
    }

    void DrawMarkBox(Gs::DrawList& list, const i32 x, const i32 centreY, const bool isMarked)
    {
        const Gs::Rect rect = {x, centreY - MARK_BOX_SIZE / 2, MARK_BOX_SIZE, MARK_BOX_SIZE};

        if (isMarked)
        {
            list.FillRect(rect, Palette::FOCUS);
            return;
        }

        DrawSquareFrame(list, rect, Palette::DIM);
    }

    i32 DrawSpinner(Gs::DrawList& list, const i32 x, const i32 centreY, const Gs::Color color, const i32 size)
    {
        const float halfSide = (static_cast<float>(size) - SPINNER_FRAME_WIDTH) / 2.0f;
        const float angle = Motion::PhaseOf(Motion::Token::SPINNER) * TURN_RADIANS;
        const float angleSin = std::sin(angle);
        const float angleCos = std::cos(angle);
        const float centreX = static_cast<float>(x) + static_cast<float>(size) / 2.0f;
        const float corners[4][2] = {
            {-halfSide, -halfSide},
            {halfSide, -halfSide},
            {halfSide, halfSide},
            {-halfSide, halfSide},
        };

        Gs::FinePoint points[4];
        for (usize i = 0; i < 4; i++)
        {
            const float pointX = centreX + corners[i][0] * angleCos - corners[i][1] * angleSin;
            const float pointY = static_cast<float>(centreY) + corners[i][0] * angleSin + corners[i][1] * angleCos;

            points[i] = {static_cast<i32>(std::lround(pointX * Gs::SUBPIXELS)),
                         static_cast<i32>(std::lround(pointY * Gs::SUBPIXELS))};
        }

        list.DrawOutline(points, color);
        return size;
    }
}
