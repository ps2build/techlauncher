#pragma once

#include "Core/Types.h"

#include <algorithm>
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
        SD_480I,
        SD_576I,
        ED_480P,
        HD_720P,
        HD_1080I,
        COUNT,
    };

    // The first mode number of `SetGsCrt` that is a digital TV mode. The numbers 0x02 and 0x03 are NTSC and PAL.
    inline constexpr u8 DIGITAL_TV_FIRST_MODE = 0x50;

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

        // True: the mode writes SMODE2 with the frame mode bit after `SetGsCrt`, because `SetGsCrt` does not leave 1080i
        // in frame mode.
        bool WritesFrameMode;

        // The size of the frame buffer in pixels. The format is PSMCT16S.
        u16 BufferWidth;
        u16 BufferHeight;

        // The position and the size of the picture in the units of the GS: DX and DW in video clock cycles, DY and DH
        // in frame lines. `MagH` and `MagV` are the magnification factors. The register holds the factor minus 1.
        u16 DisplayX;
        u16 DisplayY;
        u16 DisplayWidth;
        u16 DisplayHeight;
        u8 MagH;
        u8 MagV;

        // The video clock cycles of one output pixel. One step of the picture position across is this number of cycles.
        u8 ClocksPerPixel;

        // The number of video fields in one second.
        float FieldsPerSecond;

        // True for the digital TV modes (480p, 720p, 1080i). The console board gives an offset for the position of
        // these modes.
        [[nodiscard]] constexpr bool IsDigitalTv() const { return CrtMode >= DIGITAL_TV_FIRST_MODE; }

        // The number of pages across a frame buffer, and the number of pages in a frame buffer. A page is 64x64 pixels.
        [[nodiscard]] constexpr u32 BufferPagesAcross() const { return (BufferWidth + PAGE_SIZE - 1) / PAGE_SIZE; }

        [[nodiscard]] constexpr u32 PagesPerBuffer() const
        {
            return BufferPagesAcross() * ((BufferHeight + PAGE_SIZE - 1) / PAGE_SIZE);
        }
    };

    inline constexpr float NTSC_FIELDS = 59.94f;
    inline constexpr float PAL_FIELDS = 50.0f;

    // The position values are the values of the table in gsKit (gsInit.c, `gsKit_set_buffer_attributes`), centred for
    // the buffer size of the mode. The 1080i row has the height of the frame in lines (1080) for a buffer of 540 lines.
    inline constexpr VideoMode VIDEO_MODES[] = {
        {"480i", true, 0x02, true, false, 640, 448, 652, 50, 2560, 448, 4, 1, 4, NTSC_FIELDS},
        {"576i", true, 0x03, true, false, 640, 512, 680, 72, 2560, 512, 4, 1, 4, PAL_FIELDS},
        {"480p", false, 0x50, false, false, 720, 480, 232, 35, 1440, 480, 2, 1, 2, NTSC_FIELDS},
        {"720p", false, 0x52, false, false, 640, 720, 306, 24, 1280, 720, 2, 1, 1, NTSC_FIELDS},
        {"1080i", true, 0x51, false, true, 960, 540, 236, 38, 1920, 1080, 2, 1, 1, NTSC_FIELDS},
    };

    inline constexpr VideoModeId DEFAULT_VIDEO_MODE = VideoModeId::SD_480I;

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

    // The largest number of steps of the picture position on each axis, in both directions, in all modes.
    inline constexpr i32 PICTURE_STEPS_LIMIT = 32;

    // The largest values of the fields DX (12 bits) and DY (11 bits) of the GS register DISPLAY.
    inline constexpr i32 DISPLAY_X_MAX = 4095;
    inline constexpr i32 DISPLAY_Y_MAX = 2047;

    // The picture move that the user sets, in steps. One step is one output pixel across and one visible line down.
    struct PictureSteps
    {
        i32 X;
        i32 Y;

        [[nodiscard]] bool operator==(const PictureSteps&) const = default;
    };

    // The frame lines of one step down: an interlaced mode shows two frame lines as one line of one field.
    [[nodiscard]] constexpr i32 LinesPerStep(const VideoMode& mode)
    {
        return mode.IsInterlaced ? 2 : 1;
    }

    // `steps` in the units of the GS register DISPLAY: DX in video clock cycles, DY in frame lines.
    [[nodiscard]] constexpr PictureSteps DisplayUnitsOf(const VideoMode& mode, const PictureSteps steps)
    {
        return {steps.X * mode.ClocksPerPixel, steps.Y * LinesPerStep(mode)};
    }

    // The smallest and the largest steps of a mode. The base position of the mode table with `board`, and the width of
    // the register fields, limit them. `PICTURE_STEPS_LIMIT` limits them in all modes. `board` is the offset of the
    // console board in the units of the GS register DISPLAY.
    struct PictureLimits
    {
        PictureSteps Min;
        PictureSteps Max;
    };

    [[nodiscard]] constexpr PictureLimits PictureLimitsOf(const VideoMode& mode, const PictureSteps board = {0, 0})
    {
        const i32 clocks = mode.ClocksPerPixel;
        const i32 lines = LinesPerStep(mode);
        const i32 baseX = std::clamp(mode.DisplayX + board.X, 0, DISPLAY_X_MAX);
        const i32 baseY = std::clamp(mode.DisplayY + board.Y, 0, DISPLAY_Y_MAX);

        return {{-std::min(PICTURE_STEPS_LIMIT, baseX / clocks), -std::min(PICTURE_STEPS_LIMIT, baseY / lines)},
                {std::min(PICTURE_STEPS_LIMIT, (DISPLAY_X_MAX - baseX) / clocks),
                 std::min(PICTURE_STEPS_LIMIT, (DISPLAY_Y_MAX - baseY) / lines)}};
    }

    // `steps` moved to the nearest values inside the limits of `mode`.
    [[nodiscard]] constexpr PictureSteps ClampedSteps(const VideoMode& mode, const PictureSteps steps,
                                                      const PictureSteps board = {0, 0})
    {
        const PictureLimits limits = PictureLimitsOf(mode, board);

        return {std::clamp(steps.X, limits.Min.X, limits.Max.X), std::clamp(steps.Y, limits.Min.Y, limits.Max.Y)};
    }

    // The start and the end of a sprite edge pair on one axis, in 1/16 pixel.
    struct SpriteSpan
    {
        i32 Start;
        i32 End;
    };

    // Puts the two edges of a sprite on whole pixels. A span that has a width in the UI keeps at least 1 pixel. If the
    // numerator and the denominator are equal, the span is the UI span in 1/16 pixel.
    [[nodiscard]] SpriteSpan SnapSpan(i32 start, i32 end, ScaleAxis axis);

    // The half pixel that a sprite adds to its texture coordinates, in 1/16 texel. `texels` is the size of the source
    // area, and `span` is the snapped target on the same axis.
    [[nodiscard]] i32 HalfPixelInTexels(i32 texels, SpriteSpan span);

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
