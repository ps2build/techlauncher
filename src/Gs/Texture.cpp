#include "Gs/Texture.h"

#include "Core/Log.h"
#include "Gs/Display.h"
#include "Gs/GifChannel.h"

#include <gif_tags.h>
#include <gs_gp.h>
#include <gs_psm.h>

#include <array>
#include <bit>

namespace Gs
{
    namespace
    {
        constexpr u32 BLOCKS_PER_PAGE = 32;
        constexpr u32 VRAM_BLOCKS = 512 * BLOCKS_PER_PAGE;
        constexpr u32 PAGE_SIZE_4_BIT = 128;
        constexpr u32 PAGE_SIZE_16_BIT = 64;
        constexpr u32 PAGE_WIDTH_8_BIT = 128;
        constexpr u32 PAGE_HEIGHT_8_BIT = 64;
        constexpr u32 PIXEL_BYTES_16_BIT = 2;
        constexpr u32 QWORD_SIZE = 16;

        constexpr u32 CLUT_ENTRIES = 16;
        constexpr u32 CLUT_WIDTH = 8;
        constexpr u32 CLUT_HEIGHT = 2;
        constexpr u32 CLUT_ENTRIES_8_BIT = 256;
        constexpr u32 CLUT_SIDE_8_BIT = 16;
        constexpr u32 ALPHA_OPAQUE = 0x80;

        // Textures start after the frame buffers of the largest mode. Each allocation starts on a page.
        u32 nextBlock = TEXTURE_BASE_PAGE * BLOCKS_PER_PAGE;

        // Returns 0 if the VRAM is full. Block 0 is always a frame buffer.
        u16 AllocatePages(const u32 pages)
        {
            const u32 address = nextBlock;

            if (address + pages * BLOCKS_PER_PAGE > VRAM_BLOCKS)
            {
                Core::Log("Gs: The VRAM is full");
                return 0;
            }

            nextBlock += pages * BLOCKS_PER_PAGE;
            return static_cast<u16>(address);
        }

        // The GS spreads the pixels of a 4-bit texture over whole pages of 128x128 pixels.
        u32 PagesFor4Bit(const u32 width, const u32 height)
        {
            const u32 across = (width + PAGE_SIZE_4_BIT - 1) / PAGE_SIZE_4_BIT;
            const u32 down = (height + PAGE_SIZE_4_BIT - 1) / PAGE_SIZE_4_BIT;

            return across * down;
        }

        // A 16-bit page is 64x64 pixels.
        u32 PagesFor16Bit(const u32 width, const u32 height)
        {
            const u32 across = (width + PAGE_SIZE_16_BIT - 1) / PAGE_SIZE_16_BIT;
            const u32 down = (height + PAGE_SIZE_16_BIT - 1) / PAGE_SIZE_16_BIT;

            return across * down;
        }

        // An 8-bit page is 128x64 pixels.
        u32 PagesFor8Bit(const u32 width, const u32 height)
        {
            const u32 across = (width + PAGE_WIDTH_8_BIT - 1) / PAGE_WIDTH_8_BIT;
            const u32 down = (height + PAGE_HEIGHT_8_BIT - 1) / PAGE_HEIGHT_8_BIT;

            return across * down;
        }

        // Layout: 1 register tag, 4 transfer registers, 1 image tag. The pixel data follows in a second transfer.
        void SendTransferHeader(const u32 address, const u32 bufferWidth, const u32 format, const u32 width,
                                const u32 height, const u32 qwordCount)
        {
            alignas(16) static u64 header[12];

            header[0] = GIF_SET_TAG(4, 0, 0, 0, GIF_FLG_PACKED, 1);
            header[1] = GIF_REG_AD;
            header[2] = GS_SET_BITBLTBUF(0, 0, 0, address, bufferWidth, format);
            header[3] = GS_REG_BITBLTBUF;
            header[4] = GS_SET_TRXPOS(0, 0, 0, 0, 0);
            header[5] = GS_REG_TRXPOS;
            header[6] = GS_SET_TRXREG(width, height);
            header[7] = GS_REG_TRXREG;
            header[8] = GS_SET_TRXDIR(0);
            header[9] = GS_REG_TRXDIR;
            header[10] = GIF_SET_TAG(qwordCount, 1, 0, 0, GIF_FLG_IMAGE, 0);
            header[11] = 0;

            SendToGif(header, 6);
        }

        void Upload(const void* const pixels, const u32 byteCount, const u32 address, const u32 bufferWidth,
                    const u32 format, const u32 width, const u32 height)
        {
            const u32 qwordCount = byteCount / QWORD_SIZE;

            SendTransferHeader(address, bufferWidth, format, width, height, qwordCount);
            SendToGif(pixels, qwordCount);
            WaitGifIdle();
        }

        // A copy that `RestoreTextures` makes again. The source stays valid until the launcher stops.
        struct KeptUpload
        {
            const void* Pixels = nullptr;
            u32 ByteCount = 0;
            u32 Address = 0;
            u32 BufferWidth = 0;
            u32 Format = 0;
            u32 Width = 0;
            u32 Height = 0;
        };

        constexpr usize MAX_KEPT_UPLOADS = 32;

        std::array<KeptUpload, MAX_KEPT_UPLOADS> keptUploads;
        usize keptCount = 0;

        void UploadAndKeep(const void* const pixels, const u32 byteCount, const u32 address, const u32 bufferWidth,
                           const u32 format, const u32 width, const u32 height)
        {
            Upload(pixels, byteCount, address, bufferWidth, format, width, height);

            if (keptCount == MAX_KEPT_UPLOADS)
            {
                Core::Log("Gs: Too many uploads to keep");
                return;
            }

            keptUploads[keptCount++] = {pixels, byteCount, address, bufferWidth, format, width, height};
        }

        // The GS swaps bits 3 and 4 of the index when it reads a 256-entry colour table that the CSM1 mode stores.
        constexpr u32 ClutSlotOf(const u32 index)
        {
            return (index & ~0x18u) | (index & 0x08u) << 1 | (index & 0x10u) >> 1;
        }

        // Each entry is white. The alpha value of the entry is the index, up to 0x80.
        u16 UploadAlphaTable()
        {
            alignas(16) static u32 entries[CLUT_ENTRIES_8_BIT];

            const u16 address = AllocatePages(1);
            if (address == 0) return 0;

            for (u32 i = 0; i < CLUT_ENTRIES_8_BIT; i++)
            {
                const u32 alpha = i < ALPHA_OPAQUE ? i : ALPHA_OPAQUE;

                entries[ClutSlotOf(i)] = alpha << 24 | 0x808080;
            }

            UploadAndKeep(entries, sizeof(entries), address, 1, GS_PSM_32, CLUT_SIDE_8_BIT, CLUT_SIDE_8_BIT);
            return address;
        }

        // All fonts share one colour table. The value 0 shows that the table is not in VRAM.
        u16 alphaRampAddress = 0;

        // Each entry is white with one of 16 alpha levels. The vertex colour gives the text its colour.
        u16 AlphaRamp()
        {
            if (alphaRampAddress != 0) return alphaRampAddress;

            alignas(16) static u32 entries[CLUT_ENTRIES];

            for (u32 i = 0; i < CLUT_ENTRIES; i++)
            {
                const u32 alpha = i * 0x80 / (CLUT_ENTRIES - 1);
                entries[i] = alpha << 24 | 0x808080;
            }

            alphaRampAddress = AllocatePages(1);
            if (alphaRampAddress == 0) return 0;

            UploadAndKeep(entries, sizeof(entries), alphaRampAddress, 1, GS_PSM_32, CLUT_WIDTH, CLUT_HEIGHT);
            return alphaRampAddress;
        }
    }

    LoadedFont LoadFont(const Font& font)
    {
        const u32 atlasBytes = static_cast<u32>(font.AtlasWidth) * font.AtlasHeight / 2;

        LoadedFont loaded;
        loaded.Data = &font;
        loaded.Atlas.Address = AllocatePages(PagesFor4Bit(font.AtlasWidth, font.AtlasHeight));
        loaded.Atlas.ClutAddress = AlphaRamp();
        loaded.Atlas.BufferWidth = static_cast<u8>(font.AtlasWidth / 64);
        loaded.Atlas.WidthLog2 = static_cast<u8>(std::countr_zero(font.AtlasWidth));
        loaded.Atlas.HeightLog2 = static_cast<u8>(std::countr_zero(font.AtlasHeight));

        if (loaded.Atlas.Address == 0 || loaded.Atlas.ClutAddress == 0) return loaded;

        UploadAndKeep(font.Pixels, atlasBytes, loaded.Atlas.Address, loaded.Atlas.BufferWidth, GS_PSM_4,
                      font.AtlasWidth, font.AtlasHeight);
        return loaded;
    }

    Image ReserveImage16(const u32 width, const u32 height)
    {
        const u32 byteCount = width * height * PIXEL_BYTES_16_BIT;

        if (byteCount / QWORD_SIZE > GIF_BLOCK_SIZE)
        {
            Core::Log("Gs: The image is too large for one transfer");
            return {};
        }

        Image image;
        image.Address = AllocatePages(PagesFor16Bit(width, height));
        if (image.Address == 0) return {};

        image.BufferWidth = static_cast<u8>((width + PAGE_SIZE_16_BIT - 1) / PAGE_SIZE_16_BIT);
        image.WidthLog2 = static_cast<u8>(std::bit_width(width - 1));
        image.HeightLog2 = static_cast<u8>(std::bit_width(height - 1));
        image.Width = static_cast<u16>(width);
        image.Height = static_cast<u16>(height);

        return image;
    }

    Image LoadImage16(const u16* const pixels, const u32 width, const u32 height)
    {
        const Image image = ReserveImage16(width, height);
        if (!image) return {};

        UploadAndKeep(pixels, width * height * PIXEL_BYTES_16_BIT, image.Address, image.BufferWidth, GS_PSM_16, width,
                      height);
        return image;
    }

    AlphaMap LoadAlphaMap(const u8* const levels, const u32 width, const u32 height)
    {
        const u32 byteCount = width * height;

        if (byteCount / QWORD_SIZE > GIF_BLOCK_SIZE)
        {
            Core::Log("Gs: The alpha map is too large for one transfer");
            return {};
        }

        const u32 firstBlock = nextBlock;

        AlphaMap map;
        map.Address = AllocatePages(PagesFor8Bit(width, height));
        if (map.Address == 0) return {};

        map.ClutAddress = UploadAlphaTable();

        if (map.ClutAddress == 0)
        {
            nextBlock = firstBlock;
            return {};
        }

        map.BufferWidth = static_cast<u8>((width + PAGE_SIZE_16_BIT - 1) / PAGE_SIZE_16_BIT);
        map.WidthLog2 = static_cast<u8>(std::bit_width(width - 1));
        map.HeightLog2 = static_cast<u8>(std::bit_width(height - 1));

        UploadAndKeep(levels, byteCount, map.Address, map.BufferWidth, GS_PSM_8, width, height);
        return map;
    }

    void RestoreTextures()
    {
        for (usize i = 0; i < keptCount; i++)
        {
            const KeptUpload& kept = keptUploads[i];
            Upload(kept.Pixels, kept.ByteCount, kept.Address, kept.BufferWidth, kept.Format, kept.Width, kept.Height);
        }
    }

    void ReloadImage16(const Image& image, const u16* const pixels)
    {
        if (!image) return;

        const u32 byteCount = image.Width * image.Height * PIXEL_BYTES_16_BIT;

        Upload(pixels, byteCount, image.Address, image.BufferWidth, GS_PSM_16, image.Width, image.Height);
    }
}
