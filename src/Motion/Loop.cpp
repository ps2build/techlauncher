#include "Motion/Loop.h"

#include "Motion/Activity.h"
#include "Motion/Clock.h"
#include "Motion/Mode.h"

#include <algorithm>
#include <cmath>

namespace Motion
{
    namespace
    {
        bool IsStill(const Cycle& cycle)
        {
            return IsReduced() && !cycle.RunsReduced;
        }

        u32 FieldsOf(const float seconds)
        {
            return static_cast<u32>(std::round(FieldsIn(seconds)));
        }
    }

    float PhaseOf(const Cycle& cycle, const float headStartSeconds)
    {
        if (IsStill(cycle)) return Ease(cycle.Ease, cycle.StillPhase);

        const u32 period = std::max(1u, FieldsOf(cycle.Seconds));
        const float phase =
            static_cast<float>((Now() + FieldsOf(headStartSeconds)) % period) / static_cast<float>(period);

        NoteMoving();
        return Ease(cycle.Ease, phase);
    }

    float SwingOf(const Cycle& cycle, const float headStartSeconds)
    {
        return Swing(EASE_IN_OUT, PhaseOf(cycle, headStartSeconds));
    }

    void Advance(Spin& spin, const Cycle& cycle)
    {
        if (IsStill(cycle)) return;

        spin.Turns = std::fmod(spin.Turns + StepSeconds() / cycle.Seconds, 1.0f);
        NoteMoving();
    }

    float LoopStepSeconds()
    {
        return IsReduced() ? 0.0f : StepSeconds();
    }
}
