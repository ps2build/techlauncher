#include "Gs/VideoMode.h"
#include "Gs/VideoSelect.h"

#include <cstdio>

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
            CHECK(mode.DisplayHeight == mode.BufferHeight * mode.MagV);
            CHECK(mode.BufferPagesAcross() * Gs::PAGE_SIZE >= mode.BufferWidth);
            CHECK(mode.PagesPerBuffer() * PAGE_BYTES >= static_cast<u32>(mode.BufferWidth) * mode.BufferHeight * 2);
            CHECK(Gs::BUFFER_COUNT * mode.PagesPerBuffer() <= Gs::TEXTURE_BASE_PAGE);
            CHECK(mode.RefreshHz == 50 || mode.RefreshHz == 60);
            CHECK(!mode.AlternatesFields || mode.IsInterlaced);
        }

        CHECK(Gs::TEXTURE_BASE_PAGE < VRAM_PAGES);
        CHECK(Gs::TEXTURE_BASE_PAGE == 270);
    }

    void DefaultModeTests()
    {
        const Gs::VideoMode& mode = Gs::ModeOf(Gs::VideoModeId::HD_1080I);

        CHECK(mode.Name == "1080i");
        CHECK(mode.CrtMode == 0x51 && mode.IsInterlaced && !mode.AlternatesFields);
        CHECK(mode.BufferWidth == 960 && mode.BufferHeight == 540);
        CHECK(mode.DisplayX == 300 && mode.DisplayY == 120 && mode.DisplayWidth == 1920 && mode.DisplayHeight == 540);
        CHECK(mode.MagH == 2 && mode.MagV == 1);
        CHECK(mode.PagesPerBuffer() == 135);
        CHECK(!Gs::IsScaled(mode));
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

    Platform::PadState Held(const u16 held)
    {
        Platform::PadState pad;
        pad.Held = held;
        return pad;
    }

    void SelectTests()
    {
        Gs::VideoModeId id = Gs::VideoModeId::HD_1080I;

        CHECK(Gs::ModeOfArgument("480p", id) && id == Gs::VideoModeId::ED_480P);
        CHECK(Gs::ModeOfArgument("480i", id) && id == Gs::VideoModeId::SD_480I);
        CHECK(Gs::ModeOfArgument("576i", id) && id == Gs::VideoModeId::SD_576I);
        CHECK(Gs::ModeOfArgument("1080i", id) && id == Gs::VideoModeId::HD_1080I);
        CHECK(!Gs::ModeOfArgument("hello", id));

        using Platform::Button;
        const u16 triangle = static_cast<u16>(Button::TRIANGLE);
        const u16 square = static_cast<u16>(Button::SQUARE);

        CHECK(!Gs::ModeOfHeldButtons(Held(0), false, id));
        CHECK(!Gs::ModeOfHeldButtons(Held(static_cast<u16>(Button::CROSS)), true, id));
        CHECK(Gs::ModeOfHeldButtons(Held(triangle), false, id) && id == Gs::VideoModeId::ED_480P);
        CHECK(Gs::ModeOfHeldButtons(Held(triangle), true, id) && id == Gs::VideoModeId::ED_480P);
        CHECK(Gs::ModeOfHeldButtons(Held(square), false, id) && id == Gs::VideoModeId::SD_480I);
        CHECK(Gs::ModeOfHeldButtons(Held(square), true, id) && id == Gs::VideoModeId::SD_576I);
        CHECK(Gs::ModeOfHeldButtons(Held(triangle | square), true, id) && id == Gs::VideoModeId::ED_480P);
        CHECK(Gs::ModeOfHeldButtons(Held(square | static_cast<u16>(Button::L1)), false, id) &&
              id == Gs::VideoModeId::SD_480I);
    }
}

int main()
{
    TableTests();
    DefaultModeTests();
    NameTests();
    ScaleOneTests();
    ScaleTests();
    ScissorTests();
    SelectTests();

    std::printf("video mode tests: %d failures\n", failures);
    return failures == 0 ? 0 : 1;
}
