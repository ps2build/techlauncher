#include "Ui/ChromeBake.h"

#include "Gs/Dither.h"
#include "Ui/Palette.h"

namespace Ui
{
    namespace
    {
        using Rgb = Gs::ExactColor;

        // The values of the design boards. The ground is a vertical gradient with the middle colour from 16% to 84% of
        // the frame height.
        constexpr float GROUND_MIDDLE_START = 0.16f;
        constexpr float GROUND_MIDDLE_END = 0.84f;

        // A band is a tile of its padding box. The tile repeats under the border row.
        constexpr i32 BRUSH_PITCH = 3;
        constexpr float BRUSH_OPACITY = 0.035f;
        constexpr float HIGHLIGHT_OPACITY = 0.16f;
        constexpr float HIGHLIGHT_ROWS = 4.0f;
        constexpr float SHADE_OPACITY = 0.32f;
        constexpr float SHADE_ROWS = 7.0f;
        constexpr float LINE_OPACITY = 0.3f;
        constexpr float SHADOW_OPACITY = 0.55f;

        constexpr i32 TOP_BORDER_ROW = Layout::BAND_HEIGHT;
        constexpr i32 BOTTOM_BAND_ROW = Gs::FRAME_HEIGHT - Layout::BAND_HEIGHT;
        constexpr i32 BOTTOM_BORDER_ROW = BOTTOM_BAND_ROW - 1;
        constexpr i32 BOTTOM_CHROME_ROW = BOTTOM_BORDER_ROW - BAND_SHADOW_ROWS;

        constexpr Rgb WHITE = {255.0f, 255.0f, 255.0f};
        constexpr Rgb BLACK = {0.0f, 0.0f, 0.0f};

        constexpr Rgb RgbOf(const Gs::Color color)
        {
            return {static_cast<float>(color.R), static_cast<float>(color.G), static_cast<float>(color.B)};
        }

        Rgb Over(const Rgb below, const Rgb above, const float opacity)
        {
            return {below.R + (above.R - below.R) * opacity, below.G + (above.G - below.G) * opacity,
                    below.B + (above.B - below.B) * opacity};
        }

        // The colour at the middle of the frame row `y`.
        Rgb GroundAt(const i32 y)
        {
            const float height = static_cast<float>(Gs::FRAME_HEIGHT);
            const float position = (static_cast<float>(y) + 0.5f) / height;
            const Rgb top = RgbOf(Palette::GROUND_TOP);
            const Rgb middle = RgbOf(Palette::GROUND_MIDDLE);
            const Rgb bottom = RgbOf(Palette::GROUND_BOTTOM);

            if (position < GROUND_MIDDLE_START) return Over(top, middle, position / GROUND_MIDDLE_START);

            if (position < GROUND_MIDDLE_END) return middle;

            return Over(middle, bottom, (position - GROUND_MIDDLE_END) / (1.0f - GROUND_MIDDLE_END));
        }

        // The background of a band at column `x` in row `tileRow` of the tile: the metal, the brush line, and then the
        // highlight at the top or the shade at the bottom.
        Rgb BandAt(const i32 x, const i32 tileRow)
        {
            const float middle = static_cast<float>(tileRow) + 0.5f;
            const float shadeStart = static_cast<float>(Layout::BAND_HEIGHT) - SHADE_ROWS;

            Rgb color = RgbOf(Palette::METAL);
            if (x % BRUSH_PITCH == 0) color = Over(color, WHITE, BRUSH_OPACITY);

            if (middle < HIGHLIGHT_ROWS)
            {
                color = Over(color, WHITE, HIGHLIGHT_OPACITY * (1.0f - middle / HIGHLIGHT_ROWS));
            }

            if (middle > shadeStart) color = Over(color, BLACK, SHADE_OPACITY * (middle - shadeStart) / SHADE_ROWS);

            return color;
        }

        Rgb BorderAt(const i32 x, const i32 tileRow)
        {
            return Over(BandAt(x, tileRow), RgbOf(Palette::LINE), LINE_OPACITY);
        }

        Rgb ShadowAt(const i32 y)
        {
            return Over(GroundAt(y), BLACK, SHADOW_OPACITY);
        }

        Rgb TopChromeAt(const i32 x, const i32 y)
        {
            if (y < TOP_BORDER_ROW) return BandAt(x, y);

            if (y == TOP_BORDER_ROW) return BorderAt(x, 0);

            return ShadowAt(y);
        }

        Rgb BottomChromeAt(const i32 x, const i32 y)
        {
            if (y < BOTTOM_BORDER_ROW) return ShadowAt(y);

            if (y == BOTTOM_BORDER_ROW) return BorderAt(x, Layout::BAND_HEIGHT - 1);

            return BandAt(x, y - BOTTOM_BAND_ROW);
        }
    }

    void BakeGround(u16* const pixels)
    {
        for (i32 row = 0; row < GROUND_ROWS; row++)
        {
            const i32 y = GROUND_FIRST_ROW + row;
            const Rgb color = GroundAt(y);

            for (i32 x = 0; x < GROUND_IMAGE_WIDTH; x++)
            {
                pixels[row * GROUND_IMAGE_WIDTH + x] = Gs::DitherToTexel(color, x, y);
            }
        }
    }

    void BakeBands(u16* const pixels)
    {
        for (i32 row = 0; row < BANDS_IMAGE_HEIGHT; row++)
        {
            const bool isTop = row < CHROME_ROWS;
            const i32 y = isTop ? row : BOTTOM_CHROME_ROW + row - CHROME_ROWS;

            for (i32 x = 0; x < Gs::FRAME_WIDTH; x++)
            {
                const Rgb color = isTop ? TopChromeAt(x, y) : BottomChromeAt(x, y);

                pixels[row * Gs::FRAME_WIDTH + x] = Gs::DitherToTexel(color, x, y);
            }
        }
    }
}
