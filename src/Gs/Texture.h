#pragma once

#include "Core/Types.h"
#include "Gs/Font.h"

namespace Gs
{
    // A 4-bit texture in VRAM with a 16-entry colour table.
    struct Texture
    {
        // VRAM addresses in blocks of 256 bytes.
        u16 Address = 0;
        u16 ClutAddress = 0;

        // The buffer width in units of 64 pixels.
        u8 BufferWidth = 0;
        u8 WidthLog2 = 0;
        u8 HeightLog2 = 0;
    };

    // A 16-bit texture in VRAM. The pixels have the PSMCT16 format. The GS reads the whole texture as one image.
    struct Image
    {
        // The VRAM address in blocks of 256 bytes. The value 0 shows that the image is not in VRAM.
        u16 Address = 0;

        // The buffer width in units of 64 pixels.
        u8 BufferWidth = 0;
        u8 WidthLog2 = 0;
        u8 HeightLog2 = 0;

        u16 Width = 0;
        u16 Height = 0;

        [[nodiscard]] explicit operator bool() const { return Address != 0; }
    };

    // An 8-bit texture in VRAM with a 256-entry colour table. The colour of an entry is white. Its alpha value is the
    // index of the entry, from 0 to 128. The index 128 and all higher indexes give the alpha value 128.
    struct AlphaMap
    {
        // VRAM addresses in blocks of 256 bytes. The value 0 shows that the map is not in VRAM.
        u16 Address = 0;
        u16 ClutAddress = 0;

        // The buffer width in units of 64 pixels.
        u8 BufferWidth = 0;
        u8 WidthLog2 = 0;
        u8 HeightLog2 = 0;

        [[nodiscard]] explicit operator bool() const { return Address != 0; }
    };

    struct LoadedFont
    {
        const Font* Data = nullptr;
        Texture Atlas;
    };

    // Copies the glyph atlas to VRAM. The VRAM stays in use until the launcher stops. `font` must stay valid.
    [[nodiscard]] LoadedFont LoadFont(const Font& font);

    // Copies a 16-bit image to VRAM. The VRAM stays in use until the launcher stops. `pixels` must stay valid and have
    // 16-byte alignment, and `width` times `height` must be a multiple of 8. The result is not valid if the VRAM is full
    // or if the image is too large for one transfer.
    [[nodiscard]] Image LoadImage16(const u16* pixels, u32 width, u32 height);

    // Takes VRAM for a 16-bit image without a copy. The VRAM stays in use until the launcher stops. Fill it with
    // `ReloadImage16`. The result is not valid if the VRAM is full.
    [[nodiscard]] Image ReserveImage16(u32 width, u32 height);

    // Copies a map of alpha levels to VRAM. The VRAM stays in use until the launcher stops. `levels` must stay valid and
    // have 16-byte alignment. Each value is at most 128. `width` and `height` must be powers of 2, and `width` must be
    // at least 128. The result is not valid if the VRAM is full.
    [[nodiscard]] AlphaMap LoadAlphaMap(const u8* levels, u32 width, u32 height);

    // Copies the fonts, images and alpha maps of the Load functions to VRAM again, with the current content of their
    // sources. Call it after the VRAM was cleared, when no frame is in the GS. Reserved images are not restored.
    void RestoreTextures();

    // Copies new pixels to the VRAM of `image`. `pixels` has the same size and alignment as in `LoadImage16`. Call it
    // when no frame is in the GS.
    void ReloadImage16(const Image& image, const u16* pixels);
}
