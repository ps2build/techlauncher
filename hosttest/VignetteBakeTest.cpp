#include "Ui/VignetteBake.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <vector>

namespace
{
    int failures = 0;

    void Check(const bool condition, const char* const what)
    {
        if (condition) return;

        std::printf("FAIL: %s\n", what);
        failures++;
    }

    constexpr i32 MAP_SIZE = Ui::VIGNETTE_MAP_WIDTH * Ui::VIGNETTE_MAP_HEIGHT;

    std::vector<u8> Baked()
    {
        std::vector<u8> levels(MAP_SIZE);

        Ui::BakeVignette(levels.data());
        return levels;
    }

    float Texel(const std::vector<u8>& levels, const i32 x, const i32 y)
    {
        const i32 clampedX = std::clamp(x, 0, Ui::VIGNETTE_MAP_WIDTH - 1);
        const i32 clampedY = std::clamp(y, 0, Ui::VIGNETTE_MAP_HEIGHT - 1);

        return static_cast<float>(levels[clampedY * Ui::VIGNETTE_MAP_WIDTH + clampedX]);
    }

    // The alpha value that the GS filter gives at the centre of the UI pixel (`x`, `y`) for a map that is drawn over
    // the frame.
    float FilteredLevel(const std::vector<u8>& levels, const float x, const float y)
    {
        const float margin = static_cast<float>(Ui::VIGNETTE_MARGIN) - 0.5f;
        const float u = (x + 0.5f) / static_cast<float>(Ui::VIGNETTE_CELL_X) + margin;
        const float v = (y + 0.5f) / static_cast<float>(Ui::VIGNETTE_CELL_Y) + margin;
        const i32 left = static_cast<i32>(std::floor(u));
        const i32 top = static_cast<i32>(std::floor(v));
        const float fractionX = u - static_cast<float>(left);
        const float fractionY = v - static_cast<float>(top);

        const float upper = Texel(levels, left, top) * (1.0f - fractionX) + Texel(levels, left + 1, top) * fractionX;
        const float lower =
            Texel(levels, left, top + 1) * (1.0f - fractionX) + Texel(levels, left + 1, top + 1) * fractionX;

        return upper * (1.0f - fractionY) + lower * fractionY;
    }

    void FalloffTests()
    {
        Check(Ui::VignetteOpacityAt(480.0f, 243.0f) == 0.0f, "centre is clear");
        Check(Ui::VignetteOpacityAt(480.0f + 576.0f, 243.0f) == 0.0f, "start of the ramp is clear");
        Check(Ui::VignetteOpacityAt(0.0f, 0.0f) > 0.3f, "corner is dark");
        Check(Ui::VignetteOpacityAt(-500.0f, -500.0f) == 0.5f, "far corner has the full opacity");
        Check(Ui::VignetteOpacityAt(480.0f + 720.0f, 243.0f) == 0.5f, "end of the ramp has the full opacity");
    }

    void BakeTests()
    {
        const std::vector<u8> levels = Baked();

        for (i32 y = 0; y < Ui::VIGNETTE_MAP_HEIGHT; y++)
        {
            for (i32 x = 0; x < Ui::VIGNETTE_MAP_WIDTH; x++)
            {
                const float px = (static_cast<float>(x - Ui::VIGNETTE_MARGIN) + 0.5f) * Ui::VIGNETTE_CELL_X;
                const float py = (static_cast<float>(y - Ui::VIGNETTE_MARGIN) + 0.5f) * Ui::VIGNETTE_CELL_Y;
                const float exact = Ui::VignetteOpacityAt(px, py) * 128.0f;

                if (std::fabs(Texel(levels, x, y) - exact) > 0.5f)
                {
                    Check(false, "a texel is the rounded exact level");
                    return;
                }
            }
        }

        i32 largest = 0;
        for (const u8 level : levels) largest = std::max<i32>(largest, level);

        Check(largest == Ui::VIGNETTE_MAX_LEVEL, "the darkest level is 64");
        Check(Texel(levels, 60, 30) == 0.0f, "the middle texel is clear");
        Check(Texel(levels, 1, 1) > 35.0f, "the corner texel is dark");
    }

    void SmoothTests()
    {
        const std::vector<u8> levels = Baked();
        float largestError = 0.0f;
        float largestEdgeError = 0.0f;

        for (float y = 0.0f; y < 540.0f; y += 1.0f)
        {
            for (float x = 0.0f; x < 960.0f; x += 1.0f)
            {
                const float exact = Ui::VignetteOpacityAt(x + 0.5f, y + 0.5f) * 128.0f;
                const float error = std::fabs(FilteredLevel(levels, x, y) - exact);
                const bool isEdge = x < 1.0f || y < 1.0f || x > 958.0f || y > 538.0f;

                largestError = std::max(largestError, error);
                if (isEdge) largestEdgeError = std::max(largestEdgeError, error);
            }
        }

        std::printf("largest error of the filtered map: %.3f levels of 128, at the frame edge %.3f\n", largestError,
                    largestEdgeError);

        Check(largestError <= 2.0f, "the filtered map is within 2 levels of the exact falloff");
        Check(largestEdgeError <= 2.0f, "the filtered map is within 2 levels at the frame edge");
    }

    void CornerTests()
    {
        const std::vector<u8> levels = Baked();
        const std::array<Ui::TexelRect, 4> corners = Ui::VignetteCorners(levels.data());

        for (const Ui::TexelRect& corner : corners)
        {
            Check(corner.Width > 0 && corner.Height > 0, "each corner has dark texels");
            Check(corner.X >= Ui::VIGNETTE_MARGIN && corner.Y >= Ui::VIGNETTE_MARGIN, "corner starts in the frame");
            Check(corner.X + corner.Width <= Ui::VIGNETTE_CELLS_ACROSS + Ui::VIGNETTE_MARGIN, "corner ends in x");
            Check(corner.Y + corner.Height <= Ui::VIGNETTE_CELLS_DOWN + Ui::VIGNETTE_MARGIN, "corner ends in y");
        }

        i32 coveredPixels = 0;
        for (const Ui::TexelRect& corner : corners)
        {
            coveredPixels += corner.Width * Ui::VIGNETTE_CELL_X * corner.Height * Ui::VIGNETTE_CELL_Y;
        }

        std::printf("corner rectangles: %d UI pixels of %d\n", coveredPixels, Gs::FRAME_WIDTH * Gs::FRAME_HEIGHT);

        for (i32 y = 0; y < Ui::VIGNETTE_CELLS_DOWN; y++)
        {
            for (i32 x = 0; x < Ui::VIGNETTE_CELLS_ACROSS; x++)
            {
                const i32 tx = x + Ui::VIGNETTE_MARGIN;
                const i32 ty = y + Ui::VIGNETTE_MARGIN;

                if (Texel(levels, tx, ty) == 0.0f) continue;

                bool isCovered = false;
                for (const Ui::TexelRect& corner : corners)
                {
                    isCovered = isCovered || (tx >= corner.X && tx < corner.X + corner.Width && ty >= corner.Y &&
                                              ty < corner.Y + corner.Height);
                }

                if (!isCovered)
                {
                    Check(false, "a corner covers each dark texel");
                    return;
                }
            }
        }
    }
}

int main()
{
    FalloffTests();
    BakeTests();
    SmoothTests();
    CornerTests();

    std::printf(failures == 0 ? "All tests passed\n" : "%d failures\n", failures);
    return failures == 0 ? 0 : 1;
}
