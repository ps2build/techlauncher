#include "Ui/HomeScreen.h"

#include "Motion/Timeline.h"
#include "Storage/Pins.h"
#include "Ui/EmptyState.h"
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

        constexpr std::string_view EMPTY_TEXT = "Nothing pinned yet";

        // Keeps the focus on a pin that exists and gives new pins their motion. The cubes start again at rest if a pin
        // was added or removed, and the cubes that stay keep their turn.
        void SyncHome(HomeState& state)
        {
            const bool isChanged = state.SeenPinVersion != Storage::PinVersion();

            if (isChanged)
            {
                Release(state.Reorder);
                state.SeenPinVersion = Storage::PinVersion();
                Motion::Restart(state.Active);
            }

            const i32 count = static_cast<i32>(Storage::PinCount());

            state.Focus = std::clamp(state.Focus, 0, std::max(0, count - 1));
            if (isChanged) RebuildCarousel(state.Carousel, Storage::PinCount(), state.Focus);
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
                return;
            }

            Motion::Restart(state.Active);
            FocusCarousel(state.Carousel, state.Focus);
        }

        // The carousel already shows the new order, thus it keeps its motion.
        void DropPin(HomeState& state)
        {
            if (IsMoved(state.Reorder))
            {
                Storage::MovePin(static_cast<usize>(state.Reorder.Origin), static_cast<usize>(state.Reorder.Target));
                RestampCarousel(state.Carousel);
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
    }

    void RestartHomeMarquee(HomeState& state)
    {
        Motion::Restart(state.Active);
    }

    void UpdateHome(HomeState& state, const Platform::PadState pad, Storage::Path& launch, Storage::Pin& options)
    {
        SyncHome(state);
        if (Storage::PinCount() == 0) return;

        MoveFocus(state, pad);
        TurnCarousel(state.Carousel, state.Focus);

        if (UpdateHeldPin(state, pad)) return;

        if (pad.WasPressed(Platform::Button::SQUARE)) PickUpPin(state);
        if (pad.WasPressed(Platform::Button::CROSS)) launch = Storage::PinAt(static_cast<usize>(state.Focus)).File;
        if (pad.WasPressed(Platform::Button::TRIANGLE)) options = Storage::PinAt(static_cast<usize>(state.Focus));
    }

    void DrawHome(Gs::DrawList& list, const HomeState& state, const Fonts& fonts)
    {
        if (!HasHomeScene())
        {
            DrawEmptyState(list, EMPTY_TEXT, fonts);
            return;
        }

        DrawCarousel(list, state.Carousel, state.Focus, state.Reorder);
        DrawPinCaption(list, state.Carousel, state.Focus, state.Reorder, Motion::SecondsOf(state.Active), fonts);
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
