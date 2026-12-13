#include "Gs/VideoMode.h"
#include "Gs/VideoSelect.h"

#include <cstdio>
#include <iterator>

namespace
{
    int failures = 0;

    void Check(const bool condition, const char* const what, const int line)
    {
        if (condition) return;

        std::printf("FAIL line %d: %s\n", line, what);
        failures++;
    }

#define CHECK(condition) Check((condition), #condition, __LINE__)

    constexpr u32 VRAM_PAGES = 512;
    constexpr u32 PAGE_BYTES = 8192;

    void TableTests()
    {
        CHECK(Gs::VIDEO_MODE_COUNT == static_cast<usize>(Gs::VideoModeId::COUNT));

        for (const Gs::VideoMode& mode : Gs::VIDEO_MODES)
        {
            CHECK(!mode.Name.empty());
            CHECK(mode.BufferWidth % 8 == 0 && mode.BufferWidth <= 2048);
            CHECK(mode.BufferHeight <= 2048);
            CHECK(mode.DisplayX < 4096 && mode.DisplayY < 2048);
            CHECK(mode.DisplayWidth >= 1 && mode.DisplayWidth <= 4096);
            CHECK(mode.DisplayHeight >= 1 && mode.DisplayHeight <= 2048);
            CHECK(mode.MagH >= 1 && mode.MagH <= 16);
            CHECK(mode.MagV >= 1 && mode.MagV <= 4);
            CHECK(mode.DisplayWidth == mode.BufferWidth * mode.MagH);
            CHECK(mode.DisplayHeight == mode.BufferHeight * (mode.WritesFrameMode ? 2 : mode.MagV));
            CHECK(mode.WritesFrameMode == (mode.CrtMode == 0x51));
            CHECK(mode.IsDigitalTv() == (mode.CrtMode >= 0x50));
            CHECK(mode.BufferPagesAcross() * Gs::PAGE_SIZE >= mode.BufferWidth);
            CHECK(mode.PagesPerBuffer() * PAGE_BYTES >= static_cast<u32>(mode.BufferWidth) * mode.BufferHeight * 2);
            CHECK(Gs::BUFFER_COUNT * mode.PagesPerBuffer() <= Gs::TEXTURE_BASE_PAGE);
            CHECK(mode.FieldsPerSecond == Gs::NTSC_FIELDS || mode.FieldsPerSecond == Gs::PAL_FIELDS);
            CHECK(!mode.AlternatesFields || mode.IsInterlaced);
        }

        CHECK(Gs::TEXTURE_BASE_PAGE < VRAM_PAGES);
        CHECK(Gs::TEXTURE_BASE_PAGE == 270);
    }

    struct ExpectedMode
    {
        Gs::VideoModeId Id;
        const char* Name;
        u8 CrtMode;
        bool IsInterlaced;
        bool AlternatesFields;
        u16 BufferWidth;
        u16 BufferHeight;
        u16 DisplayX;
        u16 DisplayY;
        u16 DisplayWidth;
        u16 DisplayHeight;
        u8 MagH;
        u8 MagV;
        u32 Pages;
    };

    // The values come from gsInit.c of gsKit (`gsKit_set_buffer_attributes`), centred for each buffer.
    constexpr ExpectedMode EXPECTED[] = {
        {Gs::VideoModeId::HD_720P, "720p", 0x52, false, false, 640, 720, 306, 24, 1280, 720, 2, 1, 120},
        {Gs::VideoModeId::HD_1080I, "1080i", 0x51, true, false, 960, 540, 236, 38, 1920, 1080, 2, 1, 135},
        {Gs::VideoModeId::ED_480P, "480p", 0x50, false, false, 720, 480, 232, 35, 1440, 480, 2, 1, 96},
        {Gs::VideoModeId::SD_480I, "480i", 0x02, true, true, 640, 448, 652, 50, 2560, 448, 4, 1, 70},
        {Gs::VideoModeId::SD_576I, "576i", 0x03, true, true, 640, 512, 680, 72, 2560, 512, 4, 1, 80},
    };

    void ModeValueTests()
    {
        CHECK(std::size(EXPECTED) == Gs::VIDEO_MODE_COUNT);

        for (const ExpectedMode& expected : EXPECTED)
        {
            const Gs::VideoMode& mode = Gs::ModeOf(expected.Id);

            CHECK(mode.Name == expected.Name);
            CHECK(mode.CrtMode == expected.CrtMode);
            CHECK(mode.IsInterlaced == expected.IsInterlaced);
            CHECK(mode.AlternatesFields == expected.AlternatesFields);
            CHECK(mode.BufferWidth == expected.BufferWidth && mode.BufferHeight == expected.BufferHeight);
            CHECK(mode.DisplayX == expected.DisplayX && mode.DisplayY == expected.DisplayY);
            CHECK(mode.DisplayWidth == expected.DisplayWidth && mode.DisplayHeight == expected.DisplayHeight);
            CHECK(mode.MagH == expected.MagH && mode.MagV == expected.MagV);
            CHECK(mode.PagesPerBuffer() == expected.Pages);
        }

        CHECK(Gs::ModeOf(Gs::VideoModeId::HD_1080I).WritesFrameMode);
        CHECK(!Gs::ModeOf(Gs::VideoModeId::HD_720P).WritesFrameMode);
        CHECK(Gs::ModeOf(Gs::VideoModeId::ED_480P).IsDigitalTv());
        CHECK(!Gs::ModeOf(Gs::VideoModeId::SD_480I).IsDigitalTv());
        CHECK(!Gs::ModeOf(Gs::VideoModeId::SD_576I).IsDigitalTv());
    }

    void DefaultModeTests()
    {
        const Gs::VideoMode& mode = Gs::ModeOf(Gs::DEFAULT_VIDEO_MODE);

        CHECK(Gs::DEFAULT_VIDEO_MODE == Gs::VideoModeId::SD_480I);
        CHECK(static_cast<u8>(Gs::DEFAULT_VIDEO_MODE) == 0);
        CHECK(mode.Name == "480i" && mode.IsInterlaced && !mode.IsDigitalTv());
        CHECK(mode.BufferWidth == 640 && mode.BufferHeight == 448);
        CHECK(Gs::BUFFER_COUNT == 2);
        CHECK(Gs::IsScaled(mode));
        CHECK(!Gs::IsScaled(Gs::ModeOf(Gs::VideoModeId::HD_1080I)));
    }

    void NameTests()
    {
        Gs::VideoModeId id = Gs::VideoModeId::HD_1080I;

        CHECK(Gs::FindModeByName("480p", id) && id == Gs::VideoModeId::ED_480P);
        CHECK(Gs::FindModeByName("480i", id) && id == Gs::VideoModeId::SD_480I);
        CHECK(Gs::FindModeByName("576i", id) && id == Gs::VideoModeId::SD_576I);
        CHECK(Gs::FindModeByName("720p", id) && id == Gs::VideoModeId::HD_720P);
        CHECK(Gs::FindModeByName("1080i", id) && id == Gs::VideoModeId::HD_1080I);
        CHECK(!Gs::FindModeByName("", id));
        CHECK(!Gs::FindModeByName("480P", id));
        CHECK(!Gs::FindModeByName("480", id));
        CHECK(!Gs::FindModeByName("1080i ", id));
    }

    void ScaleOneTests()
    {
        const Gs::VideoMode& mode = Gs::ModeOf(Gs::VideoModeId::HD_1080I);

        for (i32 value = -40000; value <= 80000; value++)
        {
            if (Gs::ScaleFine(value, Gs::ScaleXOf(mode)) != value) CHECK(false);
            if (Gs::ScaleFine(value, Gs::ScaleYOf(mode)) != value) CHECK(false);
        }

        for (i32 x = 0; x < Gs::UI_WIDTH; x += 7)
        {
            for (i32 width = 1; x + width <= Gs::UI_WIDTH; width += 53)
            {
                const Gs::Scissor scissor = Gs::ScaleScissor(mode, x, 3, width, 5);

                if (scissor.Left != x || scissor.Right != x + width - 1 || scissor.Top != 3 || scissor.Bottom != 7)
                {
                    CHECK(false);
                }
            }
        }
    }

    void ScaleTests()
    {
        const Gs::VideoMode& mode = Gs::ModeOf(Gs::VideoModeId::SD_480I);

        CHECK(Gs::IsScaled(mode));

        // 640 over 960 is 2 over 3. 1.5 rounds up.
        CHECK(Gs::ScaleFine(0, Gs::ScaleXOf(mode)) == 0);
        CHECK(Gs::ScaleFine(3, Gs::ScaleXOf(mode)) == 2);
        CHECK(Gs::ScaleFine(2, Gs::ScaleXOf(mode)) == 1);
        CHECK(Gs::ScaleFine(1, Gs::ScaleXOf(mode)) == 1);
        CHECK(Gs::ScaleFine(960 * 16, Gs::ScaleXOf(mode)) == 640 * 16);
        CHECK(Gs::ScaleFine(540 * 16, Gs::ScaleYOf(mode)) == 448 * 16);
        CHECK(Gs::ScaleFine(-3, Gs::ScaleXOf(mode)) == -2 + 0);
        CHECK(Gs::ScaleFine(-1, Gs::ScaleXOf(mode)) == -1 + 0 || Gs::ScaleFine(-1, Gs::ScaleXOf(mode)) == 0);

        // The scale grows with the position and never goes back.
        i32 last = Gs::ScaleFine(0, Gs::ScaleYOf(mode));
        for (i32 value = 1; value <= 540 * 16; value++)
        {
            const i32 scaled = Gs::ScaleFine(value, Gs::ScaleYOf(mode));

            if (scaled < last) CHECK(false);
            last = scaled;
        }

        // The whole UI is the whole buffer, for each mode.
        for (const Gs::VideoMode& each : Gs::VIDEO_MODES)
        {
            const Gs::Scissor full = Gs::ScaleScissor(each, 0, 0, Gs::UI_WIDTH, Gs::UI_HEIGHT);

            CHECK(full.Left == 0 && full.Top == 0);
            CHECK(full.Right == each.BufferWidth - 1 && full.Bottom == each.BufferHeight - 1);
            CHECK(Gs::ScaleFine(Gs::UI_WIDTH * 16, Gs::ScaleXOf(each)) == each.BufferWidth * 16);
            CHECK(Gs::ScaleFine(Gs::UI_HEIGHT * 16, Gs::ScaleYOf(each)) == each.BufferHeight * 16);
        }
    }

    void ScissorTests()
    {
        const Gs::VideoMode& mode = Gs::ModeOf(Gs::VideoModeId::SD_480I);

        // x 100 to 200 is 66.67 to 133.33. The scissor takes every pixel that the rectangle touches.
        const Gs::Scissor box = Gs::ScaleScissor(mode, 100, 100, 100, 100);

        CHECK(box.Left == 66 && box.Right == 133);
        CHECK(box.Top == 82 && box.Bottom == 165);

        const Gs::Scissor tiny = Gs::ScaleScissor(mode, 10, 10, 1, 1);

        CHECK(tiny.Left <= tiny.Right && tiny.Top <= tiny.Bottom);

        // Two rectangles that share an edge leave no gap in the buffer.
        const Gs::Scissor first = Gs::ScaleScissor(mode, 0, 0, 301, 540);
        const Gs::Scissor second = Gs::ScaleScissor(mode, 301, 0, 659, 540);

        CHECK(second.Left <= first.Right + 1);

        // A rectangle larger in the buffer than in the UI (720p, vertical) stays ordered.
        const Gs::VideoMode& tall = Gs::ModeOf(Gs::VideoModeId::HD_720P);
        const Gs::Scissor stretched = Gs::ScaleScissor(tall, 0, 1, 960, 1);

        CHECK(stretched.Top == 1 && stretched.Bottom == 2);
    }

    // The pixels of a sprite on one axis: from the first pixel to the end, in whole pixels.
    bool IsWholePixels(const Gs::SpriteSpan span)
    {
        return span.Start % 16 == 0 && span.End % 16 == 0;
    }

    void SnapTests()
    {
        for (const Gs::VideoMode& mode : Gs::VIDEO_MODES)
        {
            const Gs::ScaleAxis axisX = Gs::ScaleXOf(mode);
            const Gs::ScaleAxis axisY = Gs::ScaleYOf(mode);

            // A sprite of 1 UI pixel covers at least 1 pixel of the buffer, and its edges are whole pixels.
            for (i32 y = 0; y < Gs::UI_HEIGHT; y++)
            {
                const Gs::SpriteSpan span = Gs::SnapSpan(y, y + 1, axisY);

                CHECK(IsWholePixels(span));
                CHECK(span.End - span.Start >= 16);
            }

            for (i32 x = 0; x < Gs::UI_WIDTH; x++)
            {
                const Gs::SpriteSpan span = Gs::SnapSpan(x, x + 1, axisX);

                CHECK(IsWholePixels(span));
                CHECK(span.End - span.Start >= 16);
            }

            // Two sprites that share an edge in the UI share the edge in the buffer, if no sprite grew to 1 pixel.
            for (i32 y = 1; y < Gs::UI_HEIGHT - 1; y += 7)
            {
                const Gs::SpriteSpan upper = Gs::SnapSpan(y - 1, y + 20, axisY);
                const Gs::SpriteSpan lower = Gs::SnapSpan(y + 20, y + 40, axisY);

                CHECK(upper.End == lower.Start);
            }

            // The whole UI is the whole buffer.
            const Gs::SpriteSpan all = Gs::SnapSpan(0, Gs::UI_WIDTH, axisX);

            CHECK(all.Start == 0 && all.End == mode.BufferWidth * 16);

            // A sprite without a width has no pixel.
            const Gs::SpriteSpan empty = Gs::SnapSpan(100, 100, axisX);

            CHECK(empty.Start == empty.End);
        }

        // With scale 1 the span is the UI span.
        const Gs::VideoMode& unscaled = Gs::ModeOf(Gs::VideoModeId::HD_1080I);

        for (i32 value = 0; value < Gs::UI_WIDTH; value++)
        {
            const Gs::SpriteSpan span = Gs::SnapSpan(value, value + 3, Gs::ScaleXOf(unscaled));

            CHECK(span.Start == value * 16 && span.End == (value + 3) * 16);
        }

        // 480p, 9 lines in 8: the lines where two rows round to one pixel keep 1 pixel.
        const Gs::VideoMode& progressive = Gs::ModeOf(Gs::VideoModeId::ED_480P);
        i32 shrunk = 0;

        for (i32 y = 0; y < Gs::UI_HEIGHT; y++)
        {
            const Gs::SpriteSpan span = Gs::SnapSpan(y, y + 1, Gs::ScaleYOf(progressive));

            if (span.End - span.Start != 16) shrunk++;
        }

        CHECK(shrunk == 0);
    }

    Platform::PadState Held(const u16 held, const bool isReady = true)
    {
        Platform::PadState pad;
        pad.Held = held;
        pad.IsReady = isReady;
        return pad;
    }

    constexpr u16 TRIANGLE = static_cast<u16>(Platform::Button::TRIANGLE);
    constexpr u16 SQUARE = static_cast<u16>(Platform::Button::SQUARE);

    void HalfPixelTests()
    {
        for (const Gs::VideoMode& mode : Gs::VIDEO_MODES)
        {
            for (const i32 texels : {1, 7, 12, 20, 33})
            {
                for (const Gs::ScaleAxis axis : {Gs::ScaleXOf(mode), Gs::ScaleYOf(mode)})
                {
                    const Gs::SpriteSpan span = Gs::SnapSpan(100, 100 + texels, axis);
                    const i32 nudge = Gs::HalfPixelInTexels(texels, span);
                    const i32 length = span.End - span.Start;

                    // The nudge is half of the step of one pixel, rounded to 1/16 texel.
                    CHECK(nudge >= 0);
                    CHECK(nudge * 2 * length >= texels * 256 - length);
                    CHECK(nudge * 2 * length <= texels * 256 + length);

                    if (axis.Numerator == axis.Denominator) CHECK(nudge == 8);
                }
            }
        }

        CHECK(Gs::HalfPixelInTexels(10, {160, 160}) == 0);
        CHECK(Gs::HalfPixelInTexels(10, {160, 128}) == 0);
        CHECK(Gs::HalfPixelInTexels(0, {0, 160}) == 0);
        CHECK(Gs::HalfPixelInTexels(16, {0, 16 * 16}) == 8);
        CHECK(Gs::HalfPixelInTexels(16, {0, 16 * 24}) == 5);
    }

    void ArgumentTests()
    {
        Gs::VideoModeId id = Gs::VideoModeId::HD_1080I;

        CHECK(Gs::ModeOfArgument("480p", id) && id == Gs::VideoModeId::ED_480P);
        CHECK(Gs::ModeOfArgument("480i", id) && id == Gs::VideoModeId::SD_480I);
        CHECK(Gs::ModeOfArgument("576i", id) && id == Gs::VideoModeId::SD_576I);
        CHECK(Gs::ModeOfArgument("1080i", id) && id == Gs::VideoModeId::HD_1080I);
        CHECK(Gs::ModeOfArgument("720p", id) && id == Gs::VideoModeId::HD_720P);
        CHECK(!Gs::ModeOfArgument("hello", id));

        const char* const none[] = {"host:launcher.elf"};
        Gs::BootOptions options = Gs::ParseBootArguments(1, none);

        CHECK(!options.HasMode && !options.KeepIop && options.Mode == Gs::DEFAULT_VIDEO_MODE);

        const char* const mode[] = {"host:launcher.elf", "480p"};
        options = Gs::ParseBootArguments(2, mode);
        CHECK(options.HasMode && options.Mode == Gs::VideoModeId::ED_480P && !options.KeepIop);

        const char* const keep[] = {"host:launcher.elf", "keep-iop"};
        options = Gs::ParseBootArguments(2, keep);
        CHECK(!options.HasMode && options.KeepIop);

        const char* const both[] = {"host:launcher.elf", "keep-iop", "480p"};
        options = Gs::ParseBootArguments(3, both);
        CHECK(options.HasMode && options.Mode == Gs::VideoModeId::ED_480P && options.KeepIop);

        const char* const reversed[] = {"host:launcher.elf", "576i", "keep-iop"};
        options = Gs::ParseBootArguments(3, reversed);
        CHECK(options.HasMode && options.Mode == Gs::VideoModeId::SD_576I && options.KeepIop);

        const char* const other[] = {"host:launcher.elf", "foo", "KEEP-IOP", "keep-iop-x", "480P"};
        options = Gs::ParseBootArguments(5, other);
        CHECK(!options.HasMode && !options.KeepIop);

        const char* const last[] = {"host:launcher.elf", "480p", "720p"};
        options = Gs::ParseBootArguments(3, last);
        CHECK(options.HasMode && options.Mode == Gs::VideoModeId::HD_720P);

        const char* const program[] = {"480p", "keep-iop"};
        options = Gs::ParseBootArguments(2, program);
        CHECK(!options.HasMode && options.KeepIop);

        const char* const missing[] = {"host:launcher.elf", nullptr, "480i"};
        options = Gs::ParseBootArguments(3, missing);
        CHECK(options.HasMode && options.Mode == Gs::VideoModeId::SD_480I);

        options = Gs::ParseBootArguments(0, nullptr);
        CHECK(!options.HasMode && !options.KeepIop);
    }

    void HeldButtonTests()
    {
        Gs::VideoModeId id = Gs::VideoModeId::HD_720P;

        CHECK(!Gs::ModeOfHeldButtons(0, false, id));
        CHECK(!Gs::ModeOfHeldButtons(static_cast<u16>(Platform::Button::CROSS), true, id));
        CHECK(Gs::ModeOfHeldButtons(TRIANGLE, false, id) && id == Gs::VideoModeId::SD_480I);
        CHECK(Gs::ModeOfHeldButtons(TRIANGLE, true, id) && id == Gs::VideoModeId::SD_480I);
        CHECK(Gs::ModeOfHeldButtons(SQUARE, false, id) && id == Gs::VideoModeId::SD_480I);
        CHECK(Gs::ModeOfHeldButtons(SQUARE, true, id) && id == Gs::VideoModeId::SD_576I);
        CHECK(Gs::ModeOfHeldButtons(TRIANGLE | SQUARE, true, id) && id == Gs::VideoModeId::SD_480I);
        CHECK(Gs::ModeOfHeldButtons(SQUARE | static_cast<u16>(Platform::Button::L1), false, id) &&
              id == Gs::VideoModeId::SD_480I);
    }

    void SelectorTests()
    {
        Gs::VideoModeId id = Gs::VideoModeId::HD_720P;

        {
            // Nothing is held: the selector never chooses.
            Gs::HeldModeSelector selector;

            for (u32 i = 0; i < 40; i++)
            {
                CHECK(!selector.Update(Held(0), Gs::ConsoleRegion::NTSC, id));
            }
        }

        {
            // A pad that is not ready counts no frame.
            Gs::HeldModeSelector selector;

            for (u32 i = 0; i < 40; i++)
            {
                CHECK(!selector.Update(Held(TRIANGLE, false), Gs::ConsoleRegion::NTSC, id));
            }

            for (u32 i = 0; i < Gs::HeldModeSelector::COLLECT_FRAMES; i++)
            {
                CHECK(!selector.Update(Held(TRIANGLE), Gs::ConsoleRegion::NTSC, id));
            }

            CHECK(selector.Update(Held(TRIANGLE), Gs::ConsoleRegion::NTSC, id) && id == Gs::VideoModeId::SD_480I);
            CHECK(!selector.Update(Held(TRIANGLE), Gs::ConsoleRegion::NTSC, id));
        }

        {
            // A button that is held in only one of the first frames counts.
            Gs::HeldModeSelector selector;

            CHECK(!selector.Update(Held(0), Gs::ConsoleRegion::NTSC, id));
            CHECK(!selector.Update(Held(TRIANGLE), Gs::ConsoleRegion::NTSC, id));

            for (u32 i = 2; i < Gs::HeldModeSelector::COLLECT_FRAMES; i++)
            {
                CHECK(!selector.Update(Held(0), Gs::ConsoleRegion::NTSC, id));
            }

            CHECK(selector.Update(Held(0), Gs::ConsoleRegion::NTSC, id) && id == Gs::VideoModeId::SD_480I);
        }

        {
            // A button that is pressed after the first frames does not count.
            Gs::HeldModeSelector selector;

            for (u32 i = 0; i < Gs::HeldModeSelector::COLLECT_FRAMES; i++)
            {
                CHECK(!selector.Update(Held(0), Gs::ConsoleRegion::NTSC, id));
            }

            CHECK(!selector.Update(Held(TRIANGLE), Gs::ConsoleRegion::NTSC, id));
            CHECK(!selector.Update(Held(TRIANGLE), Gs::ConsoleRegion::NTSC, id));
        }

        {
            // Square waits for the region of the console.
            Gs::HeldModeSelector selector;

            for (u32 i = 0; i < Gs::HeldModeSelector::COLLECT_FRAMES + 5; i++)
            {
                CHECK(!selector.Update(Held(SQUARE), Gs::ConsoleRegion::PENDING, id));
            }

            CHECK(selector.Update(Held(0), Gs::ConsoleRegion::PAL, id) && id == Gs::VideoModeId::SD_576I);
        }

        {
            Gs::HeldModeSelector selector;

            for (u32 i = 0; i < Gs::HeldModeSelector::COLLECT_FRAMES; i++)
            {
                CHECK(!selector.Update(Held(SQUARE), Gs::ConsoleRegion::NTSC, id));
            }

            CHECK(selector.Update(Held(SQUARE), Gs::ConsoleRegion::NTSC, id) && id == Gs::VideoModeId::SD_480I);
        }

        {
            // Triangle does not wait for the region.
            Gs::HeldModeSelector selector;

            for (u32 i = 0; i < Gs::HeldModeSelector::COLLECT_FRAMES; i++)
            {
                CHECK(!selector.Update(Held(TRIANGLE | SQUARE), Gs::ConsoleRegion::PENDING, id));
            }

            CHECK(selector.Update(Held(TRIANGLE | SQUARE), Gs::ConsoleRegion::PENDING, id) &&
                  id == Gs::VideoModeId::SD_480I);
        }
    }
}

struct ExpectedUnits
{
    Gs::VideoModeId Id;
    i32 ClocksPerPixel;
    i32 LinesPerStep;
    Gs::PictureSteps Min;
    Gs::PictureSteps Max;
};

constexpr ExpectedUnits EXPECTED_UNITS[] = {
    {Gs::VideoModeId::HD_720P, 1, 1, {-32, -24}, {32, 32}},
    {Gs::VideoModeId::HD_1080I, 1, 2, {-32, -19}, {32, 32}},
    {Gs::VideoModeId::ED_480P, 2, 1, {-32, -32}, {32, 32}},
    {Gs::VideoModeId::SD_480I, 4, 2, {-32, -25}, {32, 32}},
    {Gs::VideoModeId::SD_576I, 4, 2, {-32, -32}, {32, 32}},
};

void DisplayUnitsTests()
{
    CHECK(std::size(EXPECTED_UNITS) == Gs::VIDEO_MODE_COUNT);

    for (const ExpectedUnits& expected : EXPECTED_UNITS)
    {
        const Gs::VideoMode& mode = Gs::ModeOf(expected.Id);

        CHECK(mode.ClocksPerPixel == expected.ClocksPerPixel);
        CHECK(Gs::LinesPerStep(mode) == expected.LinesPerStep);

        const Gs::PictureSteps none = Gs::DisplayUnitsOf(mode, {0, 0});
        CHECK(none.X == 0 && none.Y == 0);

        const Gs::PictureSteps one = Gs::DisplayUnitsOf(mode, {1, 1});
        CHECK(one.X == expected.ClocksPerPixel);
        CHECK(one.Y == expected.LinesPerStep);

        const Gs::PictureSteps back = Gs::DisplayUnitsOf(mode, {-3, -3});
        CHECK(back.X == -3 * expected.ClocksPerPixel);
        CHECK(back.Y == -3 * expected.LinesPerStep);

        const Gs::PictureLimits limits = Gs::PictureLimitsOf(mode);
        CHECK(limits.Min == expected.Min);
        CHECK(limits.Max == expected.Max);

        const Gs::PictureSteps lowest = Gs::DisplayUnitsOf(mode, limits.Min);
        const Gs::PictureSteps highest = Gs::DisplayUnitsOf(mode, limits.Max);
        CHECK(mode.DisplayX + lowest.X >= 0 && mode.DisplayY + lowest.Y >= 0);
        CHECK(mode.DisplayX + highest.X <= Gs::DISPLAY_X_MAX && mode.DisplayY + highest.Y <= Gs::DISPLAY_Y_MAX);
    }

    CHECK(Gs::DisplayUnitsOf(Gs::ModeOf(Gs::VideoModeId::HD_720P), {5, 0}).X == 5);
    CHECK(Gs::DisplayUnitsOf(Gs::ModeOf(Gs::VideoModeId::ED_480P), {5, 0}).X == 10);
    CHECK(Gs::DisplayUnitsOf(Gs::ModeOf(Gs::VideoModeId::SD_480I), {5, 0}).X == 20);
}

void ClampTests()
{
    const Gs::VideoMode& p720 = Gs::ModeOf(Gs::VideoModeId::HD_720P);
    const Gs::VideoMode& i480 = Gs::ModeOf(Gs::VideoModeId::SD_480I);

    CHECK(Gs::ClampedSteps(p720, {0, -24}) == Gs::PictureSteps({0, -24}));
    CHECK(Gs::ClampedSteps(p720, {0, -26}) == Gs::PictureSteps({0, -24}));
    CHECK(Gs::ClampedSteps(p720, {40, 40}) == Gs::PictureSteps({32, 32}));
    CHECK(Gs::ClampedSteps(p720, {-40, 7}) == Gs::PictureSteps({-32, 7}));
    CHECK(Gs::ClampedSteps(i480, {1, -30}) == Gs::PictureSteps({1, -25}));

    CHECK(p720.DisplayY + Gs::DisplayUnitsOf(p720, Gs::ClampedSteps(p720, {0, -25})).Y == 0);
    CHECK(i480.DisplayY + Gs::DisplayUnitsOf(i480, Gs::ClampedSteps(i480, {0, -26})).Y == 0);

    const Gs::VideoMode& i1080 = Gs::ModeOf(Gs::VideoModeId::HD_1080I);

    CHECK(Gs::PictureLimitsOf(i1080, {0, -2}).Min.Y == -18);
    CHECK(Gs::PictureLimitsOf(i1080, {-4, 0}).Min.X == -32);
    CHECK(Gs::PictureLimitsOf(p720, {-4, 0}).Min.X == -32);
    CHECK(Gs::PictureLimitsOf(p720, {-300, 0}).Min.X == -6);
    CHECK(Gs::PictureLimitsOf(p720, {0, 0}).Max.X == 32);
    CHECK(Gs::PictureLimitsOf(p720, {3800, 0}).Max.X == 0);
    CHECK(Gs::ClampedSteps(i1080, {0, -19}, {0, -2}) == Gs::PictureSteps({0, -18}));

    for (const Gs::VideoMode& mode : Gs::VIDEO_MODES)
    {
        const i32 base = mode.DisplayY;
        const i32 next = base + Gs::DisplayUnitsOf(mode, {0, 1}).Y;
        const i32 after = base + Gs::DisplayUnitsOf(mode, {0, 2}).Y;

        CHECK(next - base == after - next);
    }
}

int main()
{
    TableTests();
    ModeValueTests();
    DefaultModeTests();
    NameTests();
    ScaleOneTests();
    ScaleTests();
    ScissorTests();
    SnapTests();
    HalfPixelTests();
    ArgumentTests();
    HeldButtonTests();
    SelectorTests();
    DisplayUnitsTests();
    ClampTests();

    std::printf("video mode tests: %d failures\n", failures);
    return failures == 0 ? 0 : 1;
}
