#include "Ui/PinCaption.h"

#include "Core/ByteSize.h"
#include "Gs/Display.h"
#include "Storage/Pins.h"
#include "Ui/Layout.h"
#include "Ui/Motion.h"
#include "Ui/Palette.h"
#include "Ui/Widgets.h"

#include <algorithm>

namespace Ui
{
    namespace
    {
        constexpr i32 CENTRE_X = (Layout::SAFE_LEFT + Layout::SAFE_RIGHT) / 2;

        constexpr i32 CAROUSEL_HEIGHT = 290;
        constexpr i32 BLOCK_GAP = 10;
        constexpr i32 CAPTION_TOP = Layout::CONTENT_TOP + CAROUSEL_HEIGHT + BLOCK_GAP;

        constexpr i32 PANE_WIDTH = 440;
        constexpr i32 PANE_HEIGHT = 40;
        constexpr i32 PANE_BORDER = 1;
        constexpr i32 PANE_LEFT = CENTRE_X - PANE_WIDTH / 2;
        constexpr i32 NAME_CENTRE_Y = CAPTION_TOP + PANE_HEIGHT / 2;
        constexpr i32 NAME_WIDTH = PANE_WIDTH - PANE_BORDER * 2;

        constexpr i32 LINE_GAP = 4;
        constexpr i32 LINE_HEIGHT = 22;
        constexpr i32 LINE_TOP = CAPTION_TOP + PANE_HEIGHT + LINE_GAP;
        constexpr i32 LINE_CENTRE_Y = LINE_TOP + LINE_HEIGHT / 2;
        constexpr i32 LINE_ITEM_GAP = 18;

        constexpr i32 TICK_TOP = LINE_TOP + LINE_HEIGHT + LINE_GAP + 2;
        constexpr i32 TICK_HEIGHT = 3;
        constexpr i32 TICK_GAP = 6;
        constexpr i32 TICK_WIDTH = 10;
        constexpr i32 FOCUSED_TICK_WIDTH = 26;

        // The sweep is a light band of 90 pixels that moves right through the pane and starts again.
        constexpr float SWEEP_SECONDS = 3.2f;
        constexpr float SWEEP_WIDTH = 90.0f;
        constexpr float SWEEP_FROM = -140.0f;
        constexpr float SWEEP_TO = 420.0f;
        constexpr float SWEEP_OPACITY = 0.07f;

        Gs::Color WithShown(const Gs::Color color, const float shown)
        {
            return {color.R, color.G, color.B, Alpha(shown)};
        }

        void DrawSweep(Gs::DrawList& list, const u32 frame)
        {
            const float progress = Ease(EASE_IN_OUT, TurnsAt(frame, SWEEP_SECONDS));
            const float left =
                static_cast<float>(PANE_LEFT + PANE_BORDER) + SWEEP_FROM + (SWEEP_TO - SWEEP_FROM) * progress;
            const float middle = left + SWEEP_WIDTH / 2.0f;
            const float top = static_cast<float>(CAPTION_TOP + PANE_BORDER);
            const float bottom = static_cast<float>(CAPTION_TOP + PANE_HEIGHT - PANE_BORDER);
            const float peak = SWEEP_OPACITY * 128.0f;

            const Gs::ClipBox inside = {static_cast<float>(PANE_LEFT + PANE_BORDER), top,
                                        static_cast<float>(PANE_LEFT + PANE_WIDTH - PANE_BORDER), bottom};
            const Gs::AlphaVertex rising[] = {
                {left, top, 0.0f}, {middle, top, peak}, {middle, bottom, peak}, {left, bottom, 0.0f}};
            const Gs::AlphaVertex falling[] = {{middle, top, peak},
                                               {middle + SWEEP_WIDTH / 2.0f, top, 0.0f},
                                               {middle + SWEEP_WIDTH / 2.0f, bottom, 0.0f},
                                               {middle, bottom, peak}};

            list.FillAlphaPolygon({0xFF, 0xFF, 0xFF}, rising, inside);
            list.FillAlphaPolygon({0xFF, 0xFF, 0xFF}, falling, inside);
        }

        void DrawName(Gs::DrawList& list, const Storage::Pin& pin, const bool isFocus, const i32 activeFrames,
                      const float shown, const Fonts& fonts)
        {
            const Gs::Color color = WithShown(Palette::TEXT, shown);

            if (isFocus)
            {
                DrawTextMarqueeCentred(list, fonts.Headline, CENTRE_X, NAME_CENTRE_Y, NAME_WIDTH, pin.Name.View(),
                                       color, activeFrames);
                return;
            }

            DrawTextFittedCentred(list, fonts.Headline, CENTRE_X, NAME_CENTRE_Y, NAME_WIDTH, pin.Name.View(), color);
        }

        // The line has the device, the size and a third item for the boot key. The third item is empty and keeps its
        // gap. The device is left out if it has no name. The size is left out if it is 0.
        void DrawDetails(Gs::DrawList& list, const Storage::Pin& pin, const float shown, const Fonts& fonts)
        {
            const Gs::Color color = WithShown(Palette::DIM, shown);
            const std::string_view device = pin.HasDevice ? Storage::Describe(pin.Device).Label : "";
            const Core::FixedString<16> size = Core::FormatByteSize(pin.Size);
            const std::string_view sizeText = pin.Size > 0 ? size.View() : "";

            const i32 deviceWidth = pin.HasDevice ? Gs::MeasureText(*fonts.Body.Data, device) + LINE_ITEM_GAP : 0;
            const i32 sizeWidth = pin.Size > 0 ? Gs::MeasureText(*fonts.Body.Data, sizeText) + LINE_ITEM_GAP : 0;
            const i32 left = CENTRE_X - (deviceWidth + sizeWidth + LINE_ITEM_GAP) / 2;

            DrawTextMiddle(list, fonts.Body, left, LINE_CENTRE_Y, device, color);
            DrawTextMiddle(list, fonts.Body, left + deviceWidth, LINE_CENTRE_Y, sizeText, color);
        }

        void DrawTicks(Gs::DrawList& list, const usize count, const i32 focus)
        {
            const i32 total = TICK_GAP * (static_cast<i32>(count) - 1) + FOCUSED_TICK_WIDTH +
                              TICK_WIDTH * (static_cast<i32>(count) - 1);
            i32 x = CENTRE_X - total / 2;

            for (usize i = 0; i < count; i++)
            {
                const bool isFocus = static_cast<i32>(i) == focus;
                const i32 width = isFocus ? FOCUSED_TICK_WIDTH : TICK_WIDTH;

                list.FillRect({x, TICK_TOP, width, TICK_HEIGHT}, isFocus ? Palette::FOCUS : Palette::DIM);
                x += width + TICK_GAP;
            }
        }
    }

    void DrawPinCaption(Gs::DrawList& list, const PinCarousel& carousel, const i32 focus, const PinReorder& order,
                        const i32 activeFrames, const u32 frame, const Fonts& fonts)
    {
        DrawLitPane(list, {PANE_LEFT, CAPTION_TOP, PANE_WIDTH, PANE_HEIGHT});
        DrawSweep(list, frame);

        for (usize i = 0; i < carousel.Count; i++)
        {
            const float shown = ValueOf(carousel.Pins[i].Shown, EASE_IN_OUT)[0];
            if (Alpha(shown) == 0) continue;

            const Storage::Pin& pin = Storage::PinAt(static_cast<usize>(ShownIndex(order, static_cast<i32>(i))));

            DrawName(list, pin, static_cast<i32>(i) == focus, activeFrames, shown, fonts);
            DrawDetails(list, pin, shown, fonts);
        }

        DrawTicks(list, carousel.Count, focus);
    }
}
