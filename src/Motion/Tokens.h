#pragma once

#include "Motion/Curve.h"
#include "Motion/Mode.h"

namespace Motion
{
    // A move from one value to another. A move that has `ReducedSeconds` of 0 jumps to the target when the Motion
    // setting is Reduced.
    struct Move
    {
        float Seconds;
        Curve Ease;
        float ReducedSeconds;
    };

    // A motion that repeats. A cycle that has `RunsReduced` set to false stands still when the Motion setting is
    // Reduced. A cycle that has `IsIconTurn` set rests at `StillPhase` while the icon turn is off.
    struct Cycle
    {
        float Seconds;
        bool RunsReduced;

        // The part of the cycle that a cycle that stands still shows, from 0 to 1, before `Ease`.
        float StillPhase = 0.0f;

        // The curve of the part from 0 to 1. A cycle that only repeats uses `LINEAR`.
        Curve Ease = LINEAR;

        bool IsIconTurn = false;
    };

    // The duration of `move` for the current Motion setting, in seconds.
    [[nodiscard]] inline float DurationOf(const Move& move)
    {
        return IsReduced() ? move.ReducedSeconds : move.Seconds;
    }

    // The durations and curves of all motions of the launcher.
    namespace Token
    {
        // The CSS curve cubic-bezier(.22, .61, .36, 1).
        inline constexpr Curve ROW_CURVE = {0.22f, 0.61f, 0.36f, 1.0f};

        inline constexpr float VEIL_HOLD = 0.15f;
        inline constexpr Move VEIL_REVEAL = {0.4f, EASE_IN_OUT, 0.0f};
        inline constexpr Move VEIL_COVER = {0.3f, EASE_IN_OUT, 0.0f};

        inline constexpr Move ROW_MOVE = {0.18f, ROW_CURVE, 0.0f};
        inline constexpr Move ROW_FADE = {0.18f, EASE_IN_OUT, 0.0f};
        inline constexpr Move CAPTION_FADE = {0.11f, EASE_IN_OUT, 0.11f};
        inline constexpr Move PIN_LIFT = {0.09f, EASE_IN_OUT, 0.0f};

        inline constexpr Move FOCUS_GLIDE = {0.06f, EASE_OUT, 0.0f};
        inline constexpr Move DIM_IN = {0.075f, EASE_OUT, 0.0f};
        inline constexpr Move DIM_OUT = {0.06f, EASE_OUT, 0.0f};
        inline constexpr Move PANEL_OPEN = {0.075f, EASE_OUT, 0.0f};
        inline constexpr Move SECTION_ENTER = {0.1f, EASE_OUT, 0.0f};
        inline constexpr Move VALUE_CHANGE = {0.06f, EASE_OUT, 0.0f};
        inline constexpr Move ARROW_NUDGE = {0.09f, EASE_IN_OUT, 0.0f};
        inline constexpr Move PROGRESS_FILL = {0.2f, LINEAR, 0.0f};

        inline constexpr Move NOTICE_IN = {0.15f, EASE_OUT, 0.15f};
        inline constexpr Move NOTICE_OUT = {0.3f, EASE_IN_OUT, 0.3f};
        inline constexpr float NOTICE_HOLD = 4.0f;

        inline constexpr Cycle CUBE = {16.0f, false, 0.0f, LINEAR, true};
        inline constexpr Cycle CUBE_FOCUSED = {5.0f, false, 0.0f, LINEAR, true};
        inline constexpr Cycle HERO_CUBE = {16.0f, false, 0.0f, LINEAR, true};
        inline constexpr Cycle HERO_CUBE_FOCUSED = {6.0f, false, 0.0f, LINEAR, true};
        // The spinner that stands still is turned by an eighth of a turn, thus it differs from the pulsing square.
        inline constexpr Cycle SPINNER = {1.4f, false, 0.125f};
        inline constexpr Cycle PULSE = {1.6f, false};
        inline constexpr Cycle SWAY = {16.0f, false};
        inline constexpr Cycle RISE = {9.0f, false};
        inline constexpr Cycle SWEEP = {3.2f, false, 0.0f, EASE_IN_OUT};

        inline constexpr float MARQUEE_HOLD_SECONDS = 1.0f;
        inline constexpr float MARQUEE_PIXELS_PER_SECOND = 60.0f;

        inline constexpr float CONFIG_WAIT = 1.5f;
        inline constexpr float WORKER_WAIT = 10.0f;
    }
}
