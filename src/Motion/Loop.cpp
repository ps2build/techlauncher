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
        if (IsStill(cycle)) return 0.0f;

        const u32 period = std::max(1u, FieldsOf(cycle.Seconds));

        NoteMoving();
        return static_cast<float>((Now() + FieldsOf(headStartSeconds)) % period) / static_cast<float>(period);
    }

    float SwingOf(const Cycle& cycle, const float headStartSeconds)
    {
        const float phase = PhaseOf(cycle, headStartSeconds);

        if (phase < 0.5f) return Ease(EASE_IN_OUT, phase * 2.0f);

        return 1.0f - Ease(EASE_IN_OUT, phase * 2.0f - 1.0f);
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
