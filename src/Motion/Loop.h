#pragma once

#include "Motion/Tokens.h"

namespace Motion
{
    // The part of `cycle` that has passed, from 0 up to but not including 1. `headStartSeconds` moves the start of the
    // cycle earlier. The value is 0 if the setting is Reduced and the cycle stands still then. The value is `StillPhase` if the cycle turns an icon and the icon turn is off. The cycle length is a
    // whole number of fields.
    [[nodiscard]] float PhaseOf(const Cycle& cycle, float headStartSeconds = 0.0f);

    // 0 to 1 to 0 over one cycle, with ease-in-out on each half.
    [[nodiscard]] float SwingOf(const Cycle& cycle, float headStartSeconds = 0.0f);

    // A turn count that keeps its value when the rate of the cycle changes. A cycle that turns an icon sets it to
    // `StillPhase` while the icon turn is off.
    struct Spin
    {
        float Turns = 0.0f;
    };

    // Adds the turns of the last clock step. Call it one time for each loop.
    void Advance(Spin& spin, const Cycle& cycle);

    // The time that a motion that has no cycle adds in one loop, in seconds. The value is 0 if the setting is Reduced.
    [[nodiscard]] float LoopStepSeconds();
}
