#include "Ui/HomeScreen.h"

#include "Storage/Pins.h"
#include "Ui/Layout.h"
#include "Ui/Palette.h"
#include "Ui/PinCaption.h"
#include "Ui/Widgets.h"

#include <algorithm>

namespace Ui
{
    namespace
    {
        constexpr Hint HINTS[] = {
            {"X", "Launch"},
            {"T", "Options"},
        };

        constexpr Hint REORDER_HINTS[] = {
            {"X", "Launch"},
            {"T", "Options"},
            {"S", "Reorder"},
        };

        constexpr Hint HELD_HINTS[] = {
            {"X", "Drop"},
            {"O", "Cancel"},
        };

        constexpr std::string_view BROWSE_BUTTONS[] = {"Left", "Right"};
        constexpr std::string_view HELP_BUTTONS[] = {"SELECT"};

        constexpr i32 CENTRE_X = (Layout::SAFE_LEFT + Layout::SAFE_RIGHT) / 2;
        constexpr i32 CENTRE_Y = (Layout::CONTENT_TOP + Layout::CONTENT_BOTTOM) / 2;

        // The empty screen is a column of a dashed box and a line of text, centred in the content area.
        constexpr i32 EMPTY_BOX = 84;
        constexpr i32 EMPTY_GAP = 14;
        constexpr i32 EMPTY_TEXT_HEIGHT = 34;
        constexpr i32 EMPTY_TOP = CENTRE_Y - (EMPTY_BOX + EMPTY_GAP + EMPTY_TEXT_HEIGHT) / 2;
        constexpr std::string_view EMPTY_TEXT = "Nothing pinned yet";

        // Keeps the focus on a pin that exists and gives new pins their motion. The cubes start again at rest if a pin
        // was added or removed.
        void SyncHome(HomeState& state)
        {
            if (state.SeenPinVersion != Storage::PinVersion())
            {
                Release(state.Reorder);
                state.Carousel = PinCarousel();
                state.SeenPinVersion = Storage::PinVersion();
                state.ActiveFrames = 0;
            }

            const i32 count = static_cast<i32>(Storage::PinCount());

            state.Focus = std::clamp(state.Focus, 0, std::max(0, count - 1));
            SyncCarousel(state.Carousel, Storage::PinCount(), state.Focus);
        }

        void MoveFocus(HomeState& state, const Platform::PadState pad)
        {
            const i32 last = static_cast<i32>(Storage::PinCount()) - 1;
            const i32 focusBefore = state.Focus;

            if (pad.DidRepeat(Platform::Button::LEFT)) state.Focus = std::max(0, state.Focus - 1);
            if (pad.DidRepeat(Platform::Button::RIGHT)) state.Focus = std::min(last, state.Focus + 1);

            if (state.Focus == focusBefore)
            {
                state.ActiveFrames++;
                return;
            }

            state.ActiveFrames = 0;
            FocusCarousel(state.Carousel, state.Focus);
        }

        // The carousel already shows the new order, thus it keeps its motion.
        void DropPin(HomeState& state)
        {
            if (IsMoved(state.Reorder))
            {
                Storage::MovePin(static_cast<usize>(state.Reorder.Origin), static_cast<usize>(state.Reorder.Target));
            }

            state.SeenPinVersion = Storage::PinVersion();
            Release(state.Reorder);
            HoldCarousel(state.Carousel, false);
        }

        void CancelPin(HomeState& state)
        {
            state.Focus = state.Reorder.Origin;
            FocusCarousel(state.Carousel, state.Focus);

            Release(state.Reorder);
            HoldCarousel(state.Carousel, false);
        }

        // Returns true if the pin was held and took the input.
        bool UpdateHeldPin(HomeState& state, const Platform::PadState pad)
        {
            if (!state.Reorder.IsHeld) return false;

            MoveHeld(state.Reorder, state.Focus, static_cast<i32>(Storage::PinCount()));

            if (pad.WasPressed(Platform::Button::SQUARE) || pad.WasPressed(Platform::Button::CROSS)) DropPin(state);
            if (pad.WasPressed(Platform::Button::CIRCLE)) CancelPin(state);

            return true;
        }

        void PickUpPin(HomeState& state)
        {
            if (Storage::PinCount() < 2) return;

            PickUp(state.Reorder, state.Focus);
            HoldCarousel(state.Carousel, true);
        }

        void DrawEmpty(Gs::DrawList& list, const Fonts& fonts)
        {
            const i32 boxLeft = CENTRE_X - EMPTY_BOX / 2;
            const i32 textWidth = Gs::MeasureText(*fonts.Headline.Data, EMPTY_TEXT);
            const i32 textCentreY = EMPTY_TOP + EMPTY_BOX + EMPTY_GAP + EMPTY_TEXT_HEIGHT / 2;

            DrawGlass(list, {boxLeft, EMPTY_TOP, EMPTY_BOX, EMPTY_BOX}, Palette::GLASS, 0.09f, 3, Corners::SQUARE);
            DrawDashedFrame(list, {boxLeft, EMPTY_TOP, EMPTY_BOX, EMPTY_BOX}, Palette::DIM);
            DrawTextMiddle(list, fonts.Headline, CENTRE_X - textWidth / 2, textCentreY, EMPTY_TEXT, Palette::TEXT);
        }
    }

    void RestartHomeMarquee(HomeState& state)
    {
        state.ActiveFrames = 0;
    }

    void UpdateHome(HomeState& state, const Platform::PadState pad, Storage::Path& launch, Storage::Pin& options)
    {
        SyncHome(state);
        if (Storage::PinCount() == 0) return;

        AdvanceCarousel(state.Carousel);
        MoveFocus(state, pad);

        if (UpdateHeldPin(state, pad)) return;

        if (pad.WasPressed(Platform::Button::SQUARE)) PickUpPin(state);
        if (pad.WasPressed(Platform::Button::CROSS)) launch = Storage::PinAt(static_cast<usize>(state.Focus)).File;
        if (pad.WasPressed(Platform::Button::TRIANGLE)) options = Storage::PinAt(static_cast<usize>(state.Focus));
    }

    void DrawHome(Gs::DrawList& list, const HomeState& state, const u32 frame, const Fonts& fonts)
    {
        if (!HasHomeScene())
        {
            DrawEmpty(list, fonts);
            return;
        }

        DrawCarousel(list, state.Carousel, state.Focus, state.Reorder, frame);
        DrawPinCaption(list, state.Carousel, state.Focus, state.Reorder, state.ActiveFrames, frame, fonts);
    }

    bool HasHomeScene()
    {
        return Storage::PinCount() > 0;
    }

    Strip HomeStrip(const HomeState& state)
    {
        if (!HasHomeScene()) return {{}, {HELP_BUTTONS, "Help"}, false};
        if (state.Reorder.IsHeld) return {HELD_HINTS, {BROWSE_BUTTONS, "Move"}, false};

        return {Storage::PinCount() > 1 ? std::span<const Hint>(REORDER_HINTS) : std::span<const Hint>(HINTS),
                {BROWSE_BUTTONS, "Browse"}, false};
    }
}
