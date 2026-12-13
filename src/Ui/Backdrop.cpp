#include "Ui/Backdrop.h"

#include "Gs/Display.h"
#include "Ui/ChromeBake.h"
#include "Ui/Palette.h"
#include "Ui/VignetteBake.h"

#include <array>

namespace Ui
{
    namespace
    {
        // The baked images. An image that is not valid shows that the VRAM was full: the chrome is not drawn.
        Gs::Image groundImage;
        Gs::Image bandsImage;

        alignas(16) u16 groundPixels[GROUND_IMAGE_WIDTH * GROUND_ROWS];
        alignas(16) u16 bandsPixels[Gs::FRAME_WIDTH * BANDS_IMAGE_HEIGHT];

        // The dark corners. The map is not valid if the VRAM was full: the corners are not drawn.
        Gs::AlphaMap vignetteMap;
        std::array<TexelRect, 4> vignetteCorners;

        alignas(16) u8 vignetteLevels[VIGNETTE_MAP_WIDTH * VIGNETTE_MAP_HEIGHT];
    }

    void LoadBackdrop()
    {
        BakeGround(groundPixels);
        BakeBands(bandsPixels);

        groundImage = Gs::LoadImage16(groundPixels, GROUND_IMAGE_WIDTH, GROUND_ROWS);
        bandsImage = Gs::LoadImage16(bandsPixels, Gs::FRAME_WIDTH, BANDS_IMAGE_HEIGHT);

        BakeVignette(vignetteLevels);
        vignetteMap = Gs::LoadAlphaMap(vignetteLevels, VIGNETTE_MAP_WIDTH, VIGNETTE_MAP_HEIGHT);
        vignetteCorners = VignetteCorners(vignetteLevels);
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
        if (!vignetteMap) return;

        for (const TexelRect& corner : vignetteCorners)
        {
            if (corner.Width == 0) continue;

            const Gs::Rect target = {(corner.X - VIGNETTE_MARGIN) * VIGNETTE_CELL_X,
                                     (corner.Y - VIGNETTE_MARGIN) * VIGNETTE_CELL_Y, corner.Width * VIGNETTE_CELL_X,
                                     corner.Height * VIGNETTE_CELL_Y};

            list.DrawAlphaMap(vignetteMap, {corner.X, corner.Y, corner.Width, corner.Height}, target, Black(1.0f));
        }
    }
}
