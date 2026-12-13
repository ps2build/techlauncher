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

        constexpr i32 SCANLINE_PITCH = 3;

        // A layer of diagonal stripes. `Degrees` is the CSS gradient angle: 0 points up and 90 points right. The
        // stripes are perpendicular to that direction. Each period starts with a stripe that is `Thickness` pixels
        // wide.
        struct Stripes
        {
            float Degrees;
            i32 Thickness;
            float Period;
            Gs::Color Color;
        };

        constexpr Stripes LIGHT_STRIPES = {112.0f, 1, 9.0f, {0xFF, 0xFF, 0xFF, Alpha(0.03f)}};
        constexpr Stripes DARK_STRIPES = {23.0f, 2, 13.0f, {0x00, 0x00, 0x00, Alpha(0.08f)}};

        constexpr float DEGREES_TO_RADIANS = 0.017453293f;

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

        void DrawScanlines(Gs::DrawList& list)
        {
            for (i32 y = SCANLINE_PITCH - 1; y < Gs::FRAME_HEIGHT; y += SCANLINE_PITCH)
            {
                list.FillRect({0, y, Gs::FRAME_WIDTH, 1}, Black(0.1f));
            }
        }

        // Clips the line `from` + t * `along` to the frame. Returns false if no part is inside.
        bool ClipToFrame(const float fromX, const float fromY, const float alongX, const float alongY, float& start,
                         float& end)
        {
            const float width = static_cast<float>(Gs::FRAME_WIDTH);
            const float height = static_cast<float>(Gs::FRAME_HEIGHT);
            const float xEnterA = (0.0f - fromX) / alongX;
            const float xEnterB = (width - fromX) / alongX;
            const float yEnterA = (0.0f - fromY) / alongY;
            const float yEnterB = (height - fromY) / alongY;

            start = std::fmax(std::fmin(xEnterA, xEnterB), std::fmin(yEnterA, yEnterB));
            end = std::fmin(std::fmax(xEnterA, xEnterB), std::fmax(yEnterA, yEnterB));

            return start < end;
        }

        void DrawStripe(Gs::DrawList& list, const float fromX, const float fromY, const float alongX,
                        const float alongY, const Gs::Color color)
        {
            float start = 0.0f;
            float end = 0.0f;
            if (!ClipToFrame(fromX, fromY, alongX, alongY, start, end)) return;

            const auto point = [&](const float t)
            {
                return Gs::FinePoint{static_cast<i32>(std::lround((fromX + alongX * t) * Gs::SUBPIXELS)),
                                     static_cast<i32>(std::lround((fromY + alongY * t) * Gs::SUBPIXELS))};
            };

            list.DrawLine(point(start), point(end), color);
        }

        void DrawStripes(Gs::DrawList& list, const Stripes& stripes)
        {
            const float angle = stripes.Degrees * DEGREES_TO_RADIANS;
            const float directionX = std::sin(angle);
            const float directionY = -std::cos(angle);
            const float width = static_cast<float>(Gs::FRAME_WIDTH);
            const float height = static_cast<float>(Gs::FRAME_HEIGHT);

            // The gradient line starts at the frame corner that is farthest against the direction.
            const float startX = directionX < 0.0f ? width : 0.0f;
            const float startY = directionY < 0.0f ? height : 0.0f;
            const float length = std::fabs(width * directionX) + std::fabs(height * directionY);

            for (float offset = 0.0f; offset < length; offset += stripes.Period)
            {
                for (i32 row = 0; row < stripes.Thickness; row++)
                {
                    const float distance = offset + static_cast<float>(row) + 0.5f;

                    DrawStripe(list, startX + directionX * distance, startY + directionY * distance, -directionY,
                               directionX, stripes.Color);
                }
            }
        }

        Gs::Color VignetteAt(const i32 x, const i32 y)
        {
            const float dx = (static_cast<float>(x) - VIGNETTE_CENTRE_X) / VIGNETTE_RADIUS_X;
            const float dy = (static_cast<float>(y) - VIGNETTE_CENTRE_Y) / VIGNETTE_RADIUS_Y;
            const float distance = std::sqrt(dx * dx + dy * dy);
            const float amount = (distance - VIGNETTE_START) / (1.0f - VIGNETTE_START);

            if (amount <= 0.0f) return Black(0.0f);

            return Black((amount < 1.0f ? amount : 1.0f) * VIGNETTE_OPACITY);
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

    void DrawOverlay(Gs::DrawList& list)
    {
        DrawStripes(list, DARK_STRIPES);
        DrawStripes(list, LIGHT_STRIPES);
        DrawScanlines(list);
        DrawVignette(list);
    }
}
