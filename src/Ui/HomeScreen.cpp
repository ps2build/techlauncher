#include "Ui/HomeScreen.h"

#include "Motion/Timeline.h"
#include "Storage/Pins.h"
#include "Ui/EmptyState.h"
#include "Ui/HomeEntries.h"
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

        constexpr Hint DISC_HINTS[] = {
            {"X", "Start"},
        };

        constexpr Hint HELD_HINTS[] = {
            {"X", "Drop"},
            {"O", "Cancel"},
        };

        constexpr std::string_view BROWSE_BUTTONS[] = {"Left", "Right"};
        constexpr std::string_view HELP_BUTTONS[] = {"SELECT"};

        constexpr std::string_view EMPTY_TEXT = "Nothing pinned yet";

        // The focus stays on the same pin when the disc entry comes or goes in front of the pins.
        i32 FocusAfterDiscChange(const i32 focus, const bool hasDisc)
        {
            return hasDisc ? focus + 1 : std::max(0, focus - 1);
        }

        // Keeps the focus on an entry that exists and gives new entries their motion. The cubes start again at rest if
        // an entry was added or removed, and the cubes that stay keep their turn. A disc that arrives gets the focus,
        // and the carousel turns to it from the pin that had the focus.
        void SyncHome(HomeState& state)
        {
            SyncHomeEntries();

            const bool isDiscChanged = state.HasSeenDisc != HasDiscEntry();
            const bool isChanged = state.SeenPinVersion != Storage::PinVersion() || isDiscChanged;

            if (isChanged)
            {
                Release(state.Reorder);
                state.SeenPinVersion = Storage::PinVersion();
                state.HasSeenDisc = HasDiscEntry();
                Motion::Restart(state.Active);
            }

            if (isDiscChanged) state.Focus = FocusAfterDiscChange(state.Focus, HasDiscEntry());

            const i32 count = static_cast<i32>(HomeEntryCount());

            state.Focus = std::clamp(state.Focus, 0, std::max(0, count - 1));
            if (isChanged) RebuildCarousel(state.Carousel, HomeEntryCount(), state.Focus);
            SyncCarousel(state.Carousel, HomeEntryCount(), state.Focus);

            if (!isDiscChanged || !HasDiscEntry()) return;

            state.Focus = 0;
            FocusCarousel(state.Carousel, state.Focus);
        }

        void MoveFocus(HomeState& state, const Platform::PadState pad)
        {
            const i32 last = static_cast<i32>(HomeEntryCount()) - 1;
            const i32 first = state.Reorder.IsHeld ? static_cast<i32>(FirstPinEntry()) : 0;
            const i32 focusBefore = state.Focus;

            if (pad.DidRepeat(Platform::Button::LEFT)) state.Focus = std::max(first, state.Focus - 1);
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
                const i32 first = static_cast<i32>(FirstPinEntry());
                Storage::MovePin(static_cast<usize>(state.Reorder.Origin - first),
                                 static_cast<usize>(state.Reorder.Target - first));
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

            // A pin does not move in front of the disc entry.
            state.Focus = std::max(state.Focus, static_cast<i32>(FirstPinEntry()));
            MoveHeld(state.Reorder, state.Focus, static_cast<i32>(HomeEntryCount()));

            if (pad.WasPressed(Platform::Button::SQUARE) || pad.WasPressed(Platform::Button::CROSS)) DropPin(state);
            if (pad.WasPressed(Platform::Button::CIRCLE)) CancelPin(state);

            return true;
        }

        void PickUpPin(HomeState& state)
        {
            if (Storage::PinCount() < 2 || state.Focus < static_cast<i32>(FirstPinEntry())) return;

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
        if (HomeEntryCount() == 0) return;

        MoveFocus(state, pad);
        TurnCarousel(state.Carousel, state.Focus);

        if (UpdateHeldPin(state, pad)) return;

        if (pad.WasPressed(Platform::Button::SQUARE)) PickUpPin(state);

        const Storage::Pin& entry = HomeEntryAt(static_cast<usize>(state.Focus));

        if (pad.WasPressed(Platform::Button::CROSS)) launch = entry.File;
        if (pad.WasPressed(Platform::Button::TRIANGLE) && !IsDiscEntry(entry)) options = entry;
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
        return HomeEntryCount() > 0;
    }

    Strip HomeStrip(const HomeState& state)
    {
        if (!HasHomeScene()) return {{}, {HELP_BUTTONS, "Help"}, false};
        if (state.Reorder.IsHeld) return {HELD_HINTS, {BROWSE_BUTTONS, "Move"}, false};
        if (HasDiscEntry() && state.Focus == 0) return {DISC_HINTS, {BROWSE_BUTTONS, "Browse"}, false};

        return {Storage::PinCount() > 1 ? std::span<const Hint>(REORDER_HINTS) : std::span<const Hint>(HINTS),
                {BROWSE_BUTTONS, "Browse"}, false};
    }
}
