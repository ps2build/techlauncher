#pragma once

#include "Gs/DrawList.h"
#include "Motion/Timeline.h"
#include "Motion/Tween.h"

namespace Ui
{
    // A black layer over the whole frame. It is opaque at start, and then fades out. It fades in again before the
    // launcher starts a program.
    struct Veil
    {
        Motion::Tween<1> Opacity;

        // The time that the veil stays opaque at start. The fade out begins when it ends.
        Motion::Timeline Hold;

        // True from the start of the fade in for a launch to the start of the fade out after a launch that failed.
        bool IsLaunching = false;
    };

    // The veil as it is at start.
    [[nodiscard]] Veil StartVeil();

    // Call this one time for each loop, before the other functions.
    void AdvanceVeil(Veil& veil);

    // Keeps the veil opaque. Call it one time for each loop, before `AdvanceVeil`, for as long as the veil must stay.
    // The fade out begins after the hold time that follows the last call.
    void HoldVeil(Veil& veil);

    // Starts the fade in for a launch. With reduced motion the veil is opaque at once.
    void CoverVeil(Veil& veil);

    // Starts the fade out after a launch that did not start a program.
    void RevealVeil(Veil& veil);

    // The controller does not work while the veil fades in for a launch.
    [[nodiscard]] bool IsVeilAcceptingInput(const Veil& veil);

    // True when the fade in for a launch has ended and the veil is opaque.
    [[nodiscard]] bool IsVeilCovered(const Veil& veil);

    void DrawVeil(Gs::DrawList& list, const Veil& veil);
}
