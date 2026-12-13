#include "Ui/Backdrop.h"

#include "Gs/Display.h"
#include "Ui/ChromeBake.h"
#include "Ui/Palette.h"

#include <cmath>

namespace Ui
{
    namespace
    {
        // The baked images. An image that is not valid shows that the VRAM was full: the chrome is not drawn.
        Gs::Image groundImage;
        Gs::Image bandsImage;

        alignas(16) u16 groundPixels[GROUND_IMAGE_WIDTH * GROUND_ROWS];
        alignas(16) u16 bandsPixels[Gs::FRAME_WIDTH * BANDS_IMAGE_HEIGHT];

        // The corners go dark outside an ellipse that is centred a little above the middle of the frame.
        constexpr i32 VIGNETTE_COLUMNS = 16;
        constexpr i32 VIGNETTE_ROWS = 9;
        constexpr i32 VIGNETTE_CELL = 60;
        constexpr float VIGNETTE_CENTRE_X = 480.0f;
        constexpr float VIGNETTE_CENTRE_Y = 243.0f;
        constexpr float VIGNETTE_RADIUS_X = 720.0f;
        constexpr float VIGNETTE_RADIUS_Y = 378.0f;
        constexpr float VIGNETTE_START = 0.8f;
        constexpr float VIGNETTE_OPACITY = 0.5f;

        Gs::Color VignetteAt(const i32 x, const i32 y)
        {
            const float dx = (static_cast<float>(x) - VIGNETTE_CENTRE_X) / VIGNETTE_RADIUS_X;
            const float dy = (static_cast<float>(y) - VIGNETTE_CENTRE_Y) / VIGNETTE_RADIUS_Y;
            const float distance = std::sqrt(dx * dx + dy * dy);
            const float amount = (distance - VIGNETTE_START) / (1.0f - VIGNETTE_START);

            if (amount <= 0.0f) return Black(0.0f);

            return Black((amount < 1.0f ? amount : 1.0f) * VIGNETTE_OPACITY);
        }
    }

    void LoadBackdrop()
    {
        BakeGround(groundPixels);
        BakeBands(bandsPixels);

        groundImage = Gs::LoadImage16(groundPixels, GROUND_IMAGE_WIDTH, GROUND_ROWS);
        bandsImage = Gs::LoadImage16(bandsPixels, Gs::FRAME_WIDTH, BANDS_IMAGE_HEIGHT);
    }

    void ReloadBackdrop()
    {
        BakeGround(groundPixels);
        BakeBands(bandsPixels);

        Gs::ReloadImage16(groundImage, groundPixels);
        Gs::ReloadImage16(bandsImage, bandsPixels);
    }

    void DrawGround(Gs::DrawList& list)
    {
        if (!groundImage) return;

        list.SetDither(false);
        list.DrawImage(groundImage, {0, 0}, {0, GROUND_FIRST_ROW, Gs::FRAME_WIDTH, GROUND_ROWS});
        list.SetDither(true);
    }

    void DrawBands(Gs::DrawList& list)
    {
        if (!bandsImage) return;

        list.SetDither(false);
        list.DrawImage(bandsImage, {0, 0}, {0, 0, Gs::FRAME_WIDTH, CHROME_ROWS});
        list.DrawImage(bandsImage, {0, CHROME_ROWS},
                       {0, Gs::FRAME_HEIGHT - CHROME_ROWS, Gs::FRAME_WIDTH, CHROME_ROWS});
        list.SetDither(true);
    }

    void DrawBackdrop(Gs::DrawList& list)
    {
        DrawGround(list);
        DrawBands(list);
    }

    void DrawVignette(Gs::DrawList& list)
    {
        for (i32 row = 0; row < VIGNETTE_ROWS; row++)
        {
            for (i32 column = 0; column < VIGNETTE_COLUMNS; column++)
            {
                const i32 x = column * VIGNETTE_CELL;
                const i32 y = row * VIGNETTE_CELL;
                const Gs::Color topLeft = VignetteAt(x, y);
                const Gs::Color topRight = VignetteAt(x + VIGNETTE_CELL, y);
                const Gs::Color bottomLeft = VignetteAt(x, y + VIGNETTE_CELL);
                const Gs::Color bottomRight = VignetteAt(x + VIGNETTE_CELL, y + VIGNETTE_CELL);

                if (topLeft.A == 0 && topRight.A == 0 && bottomLeft.A == 0 && bottomRight.A == 0) continue;

                list.FillQuad({x, y, VIGNETTE_CELL, VIGNETTE_CELL}, topLeft, topRight, bottomLeft, bottomRight);
            }
        }
    }
}
