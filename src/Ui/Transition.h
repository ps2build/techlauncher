#pragma once

#include "Motion/Curve.h"
#include "Ui/Motion.h"

#include <algorithm>
#include <array>
#include <cmath>

namespace Ui
{
    using Motion::Curve;
    using Motion::Ease;
    using Motion::EASE_IN_OUT;

    template <usize N> using Values = std::array<float, N>;

    // `N` values that move together to a new target, as a CSS transition does. The duration is in frames. All values
    // of one transition use the same progress. The functions follow the CSS rules for a new target that arrives while
    // the transition runs, including the shorter transition when the target goes back to where the transition began.
    template <usize N> struct Transition
    {
        Values<N> From = {};
        Values<N> To = {};

        // The target that makes a new target a reversal.
        Values<N> ReverseTo = {};

        // The part of the full duration that this transition lasts.
        float Shortening = 1.0f;

        i32 Duration = 0;

        // The number of frames since the transition began. The first frame has age 0.
        i32 Age = 0;
    };

    template <usize N> [[nodiscard]] bool IsRunning(const Transition<N>& transition)
    {
        return transition.Age < transition.Duration;
    }

    // The value now.
    template <usize N> [[nodiscard]] Values<N> ValueOf(const Transition<N>& transition, const Curve& curve)
    {
        if (!IsRunning(transition)) return transition.To;

        const float progress =
            Ease(curve, static_cast<float>(transition.Age) / static_cast<float>(transition.Duration));

        Values<N> value;
        for (usize i = 0; i < N; i++)
        {
            value[i] = transition.From[i] + (transition.To[i] - transition.From[i]) * progress;
        }

        return value;
    }

    // Puts the transition at rest on `value`.
    template <usize N> void Settle(Transition<N>& transition, const Values<N>& value)
    {
        transition.From = value;
        transition.To = value;
        transition.ReverseTo = value;
        transition.Shortening = 1.0f;
        transition.Duration = 0;
        transition.Age = 0;
    }

    // Moves time on by one frame. Call this one time for each frame, before `Retarget`.
    template <usize N> void Advance(Transition<N>& transition)
    {
        if (IsRunning(transition)) transition.Age++;
    }

    // Moves the value to `target` in `seconds`, from the value now.
    template <usize N>
    void Retarget(Transition<N>& transition, const Curve& curve, const Values<N>& target, const float seconds)
    {
        if (target == transition.To) return;

        const Values<N> current = ValueOf(transition, curve);
        if (target == current)
        {
            Settle(transition, target);
            return;
        }

        const bool isReversal = IsRunning(transition) && target == transition.ReverseTo;
        float shortening = 1.0f;
        Values<N> reverseTo = current;

        if (isReversal)
        {
            const float progress =
                Ease(curve, static_cast<float>(transition.Age) / static_cast<float>(transition.Duration));

            shortening =
                std::clamp(std::fabs(progress * transition.Shortening + (1.0f - transition.Shortening)), 0.0f, 1.0f);
            reverseTo = transition.To;
        }

        transition.From = current;
        transition.To = target;
        transition.ReverseTo = reverseTo;
        transition.Shortening = shortening;
        transition.Duration = std::max(1, FramesOf(seconds * shortening));
        transition.Age = 0;
    }
}
