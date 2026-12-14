#pragma once

#include "Gs/DrawList.h"
#include "Motion/Tween.h"
#include "Ui/HomeEntries.h"
#include "Ui/PinMotion.h"
#include "Ui/PinReorder.h"

namespace Ui
{
    struct PinCarousel
    {
        PinMotion Pins[MAX_HOME_ENTRIES];

        // The number of pins that have a motion.
        usize Count = 0;

        // 1 while the user holds a pin to move it, and 0 if not. The held pin is raised by this amount.
        Motion::Tween<1> Held;
    };

    // Gives each pin that is new in the list a motion at rest, as if the focus had always been on `focus`.
    void SyncCarousel(PinCarousel& carousel, usize pinCount, i32 focus);

    // Starts the motions again at rest for the pins now in the list. A pin that was in the list before keeps the turn
    // of its cube.
    void RebuildCarousel(PinCarousel& carousel, usize pinCount, i32 focus);

    // Gives each motion the identity of the pin that now stands in its place. Call it after the pins change order.
    void RestampCarousel(PinCarousel& carousel);

    // Turns the cubes by the last step of the clock. The cube of the pin that has the focus turns faster.
    void TurnCarousel(PinCarousel& carousel, i32 focus);

    // Starts the motion of all pins to the places that belong to `focus`.
    void FocusCarousel(PinCarousel& carousel, i32 focus);

    // Raises the held pin, or lowers it. Call it when the user picks up a pin or lets it go.
    void HoldCarousel(PinCarousel& carousel, bool isHeld);

    // Draws the cubes from the farthest to the nearest. `focus` is the focused pin. `order` tells which pin each place
    // shows.
    void DrawCarousel(Gs::DrawList& list, const PinCarousel& carousel, i32 focus, const PinReorder& order);
}
