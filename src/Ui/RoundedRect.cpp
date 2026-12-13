#include "Ui/RoundedRect.h"

#include <algorithm>
#include <cmath>

namespace Ui
{
    namespace
    {
        constexpr i32 RADIUS = 2;

        constexpr float OUTER_CORNER = 0.32f;
        constexpr float OUTER_NEXT = 0.91f;
        constexpr float INNER_CORNER = 0.22f;

        // Returns `color` with the alpha value times `coverage`. The alpha value is 0 if nothing is left.
        Gs::Color Covered(const Gs::Color color, const float coverage)
        {
            const float alpha = std::round(static_cast<float>(color.A) * coverage);

            return {color.R, color.G, color.B, static_cast<u8>(alpha)};
        }

        void FillPixel(Gs::DrawList& list, const i32 x, const i32 y, const Gs::Color color)
        {
            if (color.A == 0) return;

            list.FillRect({x, y, 1, 1}, color);
        }

        bool IsDrawable(const Gs::Rect rect)
        {
            return rect.Width >= RADIUS * 2 && rect.Height >= RADIUS * 2;
        }
    }

    void FillRounded(Gs::DrawList& list, const Gs::Rect rect, const Gs::Color color)
    {
        if (!IsDrawable(rect))
        {
            list.FillRect(rect, color);
            return;
        }

        const i32 right = rect.X + rect.Width;

        list.FillRect({rect.X + 2, rect.Y, rect.Width - 4, rect.Height}, color);
        list.FillRect({rect.X + 1, rect.Y + 1, 1, rect.Height - 2}, color);
        list.FillRect({right - 2, rect.Y + 1, 1, rect.Height - 2}, color);
        list.FillRect({rect.X, rect.Y + 2, 1, rect.Height - 4}, color);
        list.FillRect({right - 1, rect.Y + 2, 1, rect.Height - 4}, color);

        const i32 bottom = rect.Y + rect.Height;
        const Gs::Color next = Covered(color, OUTER_NEXT);
        const Gs::Color corner = Covered(color, OUTER_CORNER);

        FillPixel(list, rect.X + 1, rect.Y, next);
        FillPixel(list, right - 2, rect.Y, next);
        FillPixel(list, rect.X + 1, bottom - 1, next);
        FillPixel(list, right - 2, bottom - 1, next);
        FillPixel(list, rect.X, rect.Y + 1, next);
        FillPixel(list, right - 1, rect.Y + 1, next);
        FillPixel(list, rect.X, bottom - 2, next);
        FillPixel(list, right - 1, bottom - 2, next);

        FillPixel(list, rect.X, rect.Y, corner);
        FillPixel(list, right - 1, rect.Y, corner);
        FillPixel(list, rect.X, bottom - 1, corner);
        FillPixel(list, right - 1, bottom - 1, corner);
    }

    void FillRoundedRow(Gs::DrawList& list, const Gs::Rect rect, const i32 row, const Gs::Color color)
    {
        const i32 y = rect.Y + row;
        const i32 edge = std::min(row, rect.Height - 1 - row);

        if (!IsDrawable(rect) || edge >= RADIUS)
        {
            list.FillRect({rect.X, y, rect.Width, 1}, color);
            return;
        }

        const i32 inset = RADIUS - edge;
        const i32 right = rect.X + rect.Width;
        const Gs::Color next = Covered(color, OUTER_NEXT);

        list.FillRect({rect.X + inset, y, rect.Width - inset * 2, 1}, color);

        if (edge == 0)
        {
            const Gs::Color corner = Covered(color, OUTER_CORNER);

            FillPixel(list, rect.X + 1, y, next);
            FillPixel(list, right - 2, y, next);
            FillPixel(list, rect.X, y, corner);
            FillPixel(list, right - 1, y, corner);
            return;
        }

        FillPixel(list, rect.X, y, next);
        FillPixel(list, right - 1, y, next);
    }

    void FillRoundedInnerRow(Gs::DrawList& list, const Gs::Rect rect, const i32 row, const Gs::Color color)
    {
        const i32 y = rect.Y + row;
        const i32 right = rect.X + rect.Width;
        const bool isCorner = std::min(row, rect.Height - 1 - row) == 1;

        if (!isCorner)
        {
            list.FillRect({rect.X + 1, y, rect.Width - 2, 1}, color);
            return;
        }

        const Gs::Color corner = Covered(color, 1.0f - INNER_CORNER);

        list.FillRect({rect.X + 2, y, rect.Width - 4, 1}, color);
        FillPixel(list, rect.X + 1, y, corner);
        FillPixel(list, right - 2, y, corner);
    }

    void DrawRoundedFrame(Gs::DrawList& list, const Gs::Rect rect, const Gs::Color color)
    {
        DrawRoundedFrame(list, rect, color, color);
    }

    void DrawRoundedFrame(Gs::DrawList& list, const Gs::Rect rect, const Gs::Color topColor, const Gs::Color color)
    {
        const i32 right = rect.X + rect.Width;
        const i32 bottom = rect.Y + rect.Height;

        list.FillRect({rect.X + 2, rect.Y, rect.Width - 4, 1}, topColor);
        list.FillRect({rect.X + 2, bottom - 1, rect.Width - 4, 1}, color);
        list.FillRect({rect.X, rect.Y + 2, 1, rect.Height - 4}, color);
        list.FillRect({right - 1, rect.Y + 2, 1, rect.Height - 4}, color);

        const Gs::Color sideNext = Covered(color, OUTER_NEXT);
        const Gs::Color topNext = Covered(topColor, OUTER_NEXT);

        FillPixel(list, rect.X + 1, rect.Y, topNext);
        FillPixel(list, right - 2, rect.Y, topNext);
        FillPixel(list, rect.X + 1, bottom - 1, sideNext);
        FillPixel(list, right - 2, bottom - 1, sideNext);
        FillPixel(list, rect.X, rect.Y + 1, sideNext);
        FillPixel(list, right - 1, rect.Y + 1, sideNext);
        FillPixel(list, rect.X, bottom - 2, sideNext);
        FillPixel(list, right - 1, bottom - 2, sideNext);

        const Gs::Color corner = Covered(color, OUTER_CORNER);
        const Gs::Color inner = Covered(color, INNER_CORNER);

        FillPixel(list, rect.X, rect.Y, corner);
        FillPixel(list, right - 1, rect.Y, corner);
        FillPixel(list, rect.X, bottom - 1, corner);
        FillPixel(list, right - 1, bottom - 1, corner);

        FillPixel(list, rect.X + 1, rect.Y + 1, inner);
        FillPixel(list, right - 2, rect.Y + 1, inner);
        FillPixel(list, rect.X + 1, bottom - 2, inner);
        FillPixel(list, right - 2, bottom - 2, inner);
    }
}
