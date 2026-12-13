#pragma once

#include "Motion/Activity.h"
#include "Motion/Clock.h"
#include "Motion/Curve.h"
#include "Motion/Mode.h"
#include "Motion/Tokens.h"

#include <algorithm>
#include <array>
#include <cmath>

namespace Motion
{
    template <usize N> using Values = std::array<float, N>;

    // `N` values that move together to a new target, as a CSS transition does. All values of one tween use the same
    // progress. A new target that arrives while the tween runs follows the CSS rules, including the shorter tween
    // when the target goes back to where the tween began.
    template <usize N> struct Tween
    {
        Values<N> From = {};
        Values<N> To = {};

        // The target that makes a new target a reversal.
        Values<N> ReverseTo = {};

        // The part of the full duration that this tween lasts.
        float Shortening = 1.0f;

        Curve Ease = LINEAR;
        Field Start = 0;

        // The duration in fields. The value 0 means that the tween is at rest.
        u32 Fields = 0;
    };

    template <usize N> [[nodiscard]] bool IsRunning(const Tween<N>& tween)
    {
        return tween.Fields > 0 && Now() - tween.Start < tween.Fields;
    }

    // The value now. A running tween notes that the picture changes in the next field.
    template <usize N> [[nodiscard]] Values<N> ValueOf(const Tween<N>& tween)
    {
        if (!IsRunning(tween)) return tween.To;

        NoteMoving();

        const float progress =
            Motion::Ease(tween.Ease, static_cast<float>(Now() - tween.Start) / static_cast<float>(tween.Fields));

        Values<N> value;
        for (usize i = 0; i < N; i++)
        {
            value[i] = tween.From[i] + (tween.To[i] - tween.From[i]) * progress;
        }

        return value;
    }

    // Puts the tween at rest on `value`.
    template <usize N> void Settle(Tween<N>& tween, const Values<N>& value)
    {
        if (value != tween.To) NoteMoving();

        tween.From = value;
        tween.To = value;
        tween.ReverseTo = value;
        tween.Shortening = 1.0f;
        tween.Fields = 0;
        tween.Start = Now();
    }

    // Moves the value to `target` with `move`, from the value now.
    template <usize N> void Start(Tween<N>& tween, const Move& move, const Values<N>& target)
    {
        if (target == tween.To) return;

        const float seconds = IsReduced() ? move.ReducedSeconds : move.Seconds;
        const Values<N> current = ValueOf(tween);

        if (seconds <= 0.0f || target == current)
        {
            Settle(tween, target);
            return;
        }

        const bool isReversal = IsRunning(tween) && target == tween.ReverseTo;
        float shortening = 1.0f;
        Values<N> reverseTo = current;

        if (isReversal)
        {
            const float progress = Motion::Ease(
                tween.Ease, static_cast<float>(Now() - tween.Start) / static_cast<float>(tween.Fields));

            shortening = std::clamp(std::fabs(progress * tween.Shortening + (1.0f - tween.Shortening)), 0.0f, 1.0f);
            reverseTo = tween.To;
        }

        tween.From = current;
        tween.To = target;
        tween.ReverseTo = reverseTo;
        tween.Shortening = shortening;
        tween.Ease = move.Ease;
        tween.Start = Now();
        tween.Fields = static_cast<u32>(std::max(1.0f, std::round(FieldsIn(seconds * shortening))));

        NoteMoving();
    }
}
