#include "Ui/Backdrop.h"

#include "Gs/Display.h"
#include "Ui/ChromeBake.h"

namespace Ui
{
    namespace
    {
        // The baked images. An image that is not valid shows that the VRAM was full: the chrome is not drawn.
        Gs::Image groundImage;
        Gs::Image bandsImage;

        alignas(16) u16 groundPixels[GROUND_IMAGE_WIDTH * GROUND_ROWS];
        alignas(16) u16 bandsPixels[Gs::FRAME_WIDTH * BANDS_IMAGE_HEIGHT];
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
}
