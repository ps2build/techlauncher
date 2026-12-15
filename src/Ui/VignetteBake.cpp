#include "Ui/VignetteBake.h"

#include "Core/Round.h"

#include <algorithm>
#include <cmath>

namespace Ui
{
    namespace
    {
        constexpr float VIGNETTE_CENTRE_X = 480.0f;
        constexpr float VIGNETTE_CENTRE_Y = 243.0f;
        constexpr float VIGNETTE_RADIUS_X = 720.0f;
        constexpr float VIGNETTE_RADIUS_Y = 378.0f;
        constexpr float VIGNETTE_START = 0.8f;
        constexpr float VIGNETTE_OPACITY = 0.5f;

        float CellCentre(const i32 index, const i32 cell)
        {
            return (static_cast<float>(index - VIGNETTE_MARGIN) + 0.5f) * static_cast<float>(cell);
        }

        bool IsDark(const u8* const levels, const i32 x, const i32 y)
        {
            return levels[(y + VIGNETTE_MARGIN) * VIGNETTE_MAP_WIDTH + x + VIGNETTE_MARGIN] != 0;
        }

        // The cells of one quarter of the frame, as a part of the cell grid.
        TexelRect QuarterCorner(const u8* const levels, const i32 firstX, const i32 firstY, const i32 width,
                                const i32 height)
        {
            i32 left = firstX + width;
            i32 right = firstX - 1;
            i32 top = firstY + height;
            i32 bottom = firstY - 1;

            for (i32 y = firstY; y < firstY + height; y++)
            {
                for (i32 x = firstX; x < firstX + width; x++)
                {
                    if (!IsDark(levels, x, y)) continue;

                    left = std::min(left, x);
                    right = std::max(right, x);
                    top = std::min(top, y);
                    bottom = std::max(bottom, y);
                }
            }

            if (right < left) return {};

            left = std::max(left - 1, firstX);
            top = std::max(top - 1, firstY);
            right = std::min(right + 1, firstX + width - 1);
            bottom = std::min(bottom + 1, firstY + height - 1);

            return {left + VIGNETTE_MARGIN, top + VIGNETTE_MARGIN, right - left + 1, bottom - top + 1};
        }
    }

    float VignetteOpacityAt(const float x, const float y)
    {
        const float dx = (x - VIGNETTE_CENTRE_X) / VIGNETTE_RADIUS_X;
        const float dy = (y - VIGNETTE_CENTRE_Y) / VIGNETTE_RADIUS_Y;
        const float distance = std::sqrt(dx * dx + dy * dy);
        const float amount = (distance - VIGNETTE_START) / (1.0f - VIGNETTE_START);

        return std::clamp(amount, 0.0f, 1.0f) * VIGNETTE_OPACITY;
    }

    void BakeVignette(u8* const levels)
    {
        for (i32 row = 0; row < VIGNETTE_MAP_HEIGHT; row++)
        {
            const float y = CellCentre(row, VIGNETTE_CELL_Y);

            for (i32 column = 0; column < VIGNETTE_MAP_WIDTH; column++)
            {
                const float opacity = VignetteOpacityAt(CellCentre(column, VIGNETTE_CELL_X), y);

                levels[row * VIGNETTE_MAP_WIDTH + column] = static_cast<u8>(Core::RoundToInt(opacity * 128.0f));
            }
        }
    }

    std::array<TexelRect, 4> VignetteCorners(const u8* const levels)
    {
        const i32 halfAcross = VIGNETTE_CELLS_ACROSS / 2;
        const i32 halfDown = VIGNETTE_CELLS_DOWN / 2;

        return {QuarterCorner(levels, 0, 0, halfAcross, halfDown),
                QuarterCorner(levels, halfAcross, 0, VIGNETTE_CELLS_ACROSS - halfAcross, halfDown),
                QuarterCorner(levels, 0, halfDown, halfAcross, VIGNETTE_CELLS_DOWN - halfDown),
                QuarterCorner(levels, halfAcross, halfDown, VIGNETTE_CELLS_ACROSS - halfAcross,
                              VIGNETTE_CELLS_DOWN - halfDown)};
    }
}
