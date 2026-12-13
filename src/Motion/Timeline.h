#pragma once

#include "Motion/Clock.h"
#include "Motion/Tokens.h"

namespace Motion
{
    // A time span that begins at one moment. It ends after `Fields` fields. A timeline of 0 seconds does not end:
    // it measures the time since it began.
    struct Timeline
    {
        Field Start = 0;
        u32 Fields = 0;
        bool IsBegun = false;
        bool IsWall = false;
    };

    void Begin(Timeline& timeline, float seconds);

    // Begins a span of `in`, then `holdSeconds`, then `out`, for use with `EnvelopeOf`.
    void BeginEnvelope(Timeline& timeline, const Move& in, float holdSeconds, const Move& out);

    // Begins a span of one swing of `move`, for use with `SwingOf`. A move that has no duration for the current Motion
    // setting does not begin the span.
    void BeginSwing(Timeline& timeline, const Move& move);

    // Starts a stopwatch: a timeline that measures the time since this call. It does not note motion, because the
    // caller can restart it in each loop.
    void Restart(Timeline& timeline);

    // Starts a stopwatch for a timeout. It counts the fields of a long stop in full, which `Restart` does not.
    void RestartWall(Timeline& timeline);

    // Puts the timeline back to the state before `Begin`.
    void Stop(Timeline& timeline);

    // True from `Begin` to the end of the span. A running timeline notes that the picture changes in the next field.
    [[nodiscard]] bool IsRunning(const Timeline& timeline);

    // True from `Begin` to the end of the span. It does not note motion.
    [[nodiscard]] bool IsOpen(const Timeline& timeline);

    // True after the span ended.
    [[nodiscard]] bool IsDone(const Timeline& timeline);

    // The part of the span that has passed, from 0 to 1. The value is 1 for a timeline that did not begin.
    [[nodiscard]] float ProgressOf(const Timeline& timeline);

    // The opacity of an envelope: 0 to 1 over `in`, 1 over the hold, and 1 to 0 over `out`. The value is 0 if the span
    // is not running. It notes motion in the first and the last part only, because the picture stands still in the
    // hold. Call it in each loop to wake the frame gate at the start of the last part.
    [[nodiscard]] float EnvelopeOf(const Timeline& timeline, const Move& in, float holdSeconds, const Move& out);

    // Notes the motion of an envelope as `EnvelopeOf` does, and does not return the opacity.
    void NoteEnvelope(const Timeline& timeline, const Move& in, float holdSeconds, const Move& out);

    // 0 to 1 to 0 over the span, with the curve of `move` on each half. The value is 0 if the span is not running.
    [[nodiscard]] float SwingOf(const Timeline& timeline, const Move& move);

    // The time since `Begin`, in seconds. The value is 0 for a timeline that did not begin.
    [[nodiscard]] float SecondsOf(const Timeline& timeline);
}
