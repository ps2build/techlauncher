#pragma once

#include "Core/Types.h"

#include <string_view>

namespace Gs
{
    // The UI draws in a space of 960x540 pixels in each mode. The draw list scales it to the buffer of the mode.
    inline constexpr i32 UI_WIDTH = 960;
    inline constexpr i32 UI_HEIGHT = 540;

    inline constexpr u32 BUFFER_COUNT = 2;
    inline constexpr u32 PAGE_SIZE = 64;

    // The value 0 is the default mode.
    enum class VideoModeId : u8
    {
        HD_1080I,
        HD_720P,
        ED_480P,
        SD_480I,
        SD_576I,
        COUNT,
    };

    // One video mode: the arguments of `SetGsCrt`, the frame buffer, and the values of the GS register DISPLAY.
    struct VideoMode
    {
        std::string_view Name;

        bool IsInterlaced;

        // The mode number that `SetGsCrt` takes.
        u8 CrtMode;

        // True: the GS reads alternate lines of the buffer in the two fields. False: the GS reads each line in each
        // field.
        bool AlternatesFields;

        // The size of the frame buffer in pixels. The format is PSMCT16S.
        u16 BufferWidth;
        u16 BufferHeight;

        // The position and the size of the picture in the units of the GS: DX and DW in video clock cycles, DY and DH
        // in lines. `MagH` and `MagV` are the magnification factors. The register holds the factor minus 1.
        u16 DisplayX;
        u16 DisplayY;
        u16 DisplayWidth;
        u16 DisplayHeight;
        u8 MagH;
        u8 MagV;

        u8 RefreshHz;

        // The number of pages across a frame buffer, and the number of pages in a frame buffer. A page is 64x64 pixels.
        [[nodiscard]] constexpr u32 BufferPagesAcross() const { return (BufferWidth + PAGE_SIZE - 1) / PAGE_SIZE; }

        [[nodiscard]] constexpr u32 PagesPerBuffer() const
        {
            return BufferPagesAcross() * ((BufferHeight + PAGE_SIZE - 1) / PAGE_SIZE);
        }
    };

    inline constexpr VideoMode VIDEO_MODES[] = {
        {"1080i", true, 0x51, false, 960, 540, 300, 120, 1920, 540, 2, 1, 60},
        {"720p", false, 0x52, false, 640, 720, 420, 40, 1280, 720, 2, 1, 60},
        {"480p", false, 0x50, false, 720, 480, 232, 35, 1440, 480, 2, 1, 60},
        {"480i", true, 0x02, true, 640, 448, 652, 50, 2560, 448, 4, 1, 60},
        {"576i", true, 0x03, true, 640, 512, 680, 72, 2560, 512, 4, 1, 50},
    };

    inline constexpr usize VIDEO_MODE_COUNT = sizeof(VIDEO_MODES) / sizeof(VIDEO_MODES[0]);

    [[nodiscard]] constexpr const VideoMode& ModeOf(const VideoModeId id)
    {
        return VIDEO_MODES[static_cast<usize>(id)];
    }

    [[nodiscard]] constexpr u32 LargestBufferPages()
    {
        u32 largest = 0;

        for (const VideoMode& mode : VIDEO_MODES)
        {
            if (mode.PagesPerBuffer() > largest) largest = mode.PagesPerBuffer();
        }

        return largest;
    }

    // Textures start after the largest frame buffer layout, thus no texture moves when the mode changes.
    inline constexpr u32 TEXTURE_BASE_PAGE = BUFFER_COUNT * LargestBufferPages();

    // Returns false if `name` is not the name of a mode.
    [[nodiscard]] bool FindModeByName(std::string_view name, VideoModeId& id);

    // The position of one UI coordinate in the buffer is the coordinate times `Numerator` over `Denominator`. The
    // fraction is the size of the buffer over the size of the UI.
    struct ScaleAxis
    {
        i32 Numerator;
        i32 Denominator;
    };

    [[nodiscard]] constexpr ScaleAxis ScaleXOf(const VideoMode& mode) { return {mode.BufferWidth, UI_WIDTH}; }
    [[nodiscard]] constexpr ScaleAxis ScaleYOf(const VideoMode& mode) { return {mode.BufferHeight, UI_HEIGHT}; }

    [[nodiscard]] constexpr bool IsScaled(const VideoMode& mode)
    {
        return mode.BufferWidth != UI_WIDTH || mode.BufferHeight != UI_HEIGHT;
    }

    // Scales a position that has 4 fraction bits. The result is rounded to the nearest value. If the numerator and the
    // denominator are equal, the result is `value`.
    [[nodiscard]] i32 ScaleFine(i32 value, ScaleAxis axis);

    // The scissor rectangle in buffer pixels. The two corners are inside the rectangle.
    struct Scissor
    {
        i32 Left;
        i32 Right;
        i32 Top;
        i32 Bottom;
    };

    // The buffer pixels that the UI rectangle touches.
    [[nodiscard]] Scissor ScaleScissor(const VideoMode& mode, i32 x, i32 y, i32 width, i32 height);
}
