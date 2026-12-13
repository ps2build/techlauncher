#pragma once

#include "Core/Types.h"
#include "Motion/Loop.h"
#include "Motion/Tween.h"

#include <span>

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

        // The hash of the pin file. It tells which pin the motion belongs to when the pin list changes.
        u32 Identity = 0;
    };

    // Sets the identity of each motion in `motions` to the entry of `identities` at the same index.
    void StampIdentities(std::span<PinMotion> motions, std::span<const u32> identities);

    // Copies the turn of each pin in `previous` to the pin in `next` that has the same identity.
    void CarryTurns(std::span<PinMotion> next, std::span<const PinMotion> previous);
}
