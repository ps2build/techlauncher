#pragma once

#include "Gs/DrawList.h"
#include "Ui/PinReorder.h"
#include "Storage/Pins.h"
#include "Motion/Loop.h"
#include "Motion/Tween.h"

namespace Ui
{
    // The motion of one pin in the row of cubes. All values move when the focus moves.
    struct PinMotion
    {
        // The x offset from the middle of the frame, in pixels, and the scale of the cube and its reflection.
        Motion::Tween<2> Place;

        // The opacity of the cube and its reflection.
        Motion::Tween<1> Opacity;

        // 1 for the pin that has the focus, and 0 for the other pins. The name, the details and the tick use it.
        Motion::Tween<1> Shown;

        // The turn of the cube. The cube of the focused pin turns faster.
        Motion::Spin Turn;
    };

    struct PinCarousel
    {
        PinMotion Pins[Storage::MAX_PINS];

        // The number of pins that have a motion.
        usize Count = 0;

        // 1 while the user holds a pin to move it, and 0 if not. The held pin is raised by this amount.
        Motion::Tween<1> Held;
    };

    // Gives each pin that is new in the list a motion at rest, as if the focus had always been on `focus`.
    void SyncCarousel(PinCarousel& carousel, usize pinCount, i32 focus);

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
