#include "Motion/Timeline.h"

#include "Motion/Activity.h"

#include <algorithm>
#include <cmath>

namespace Motion
{
    namespace
    {
        bool IsSpanOpen(const Timeline& timeline)
        {
            return timeline.IsBegun && timeline.Fields > 0 && Now() - timeline.Start < timeline.Fields;
        }
    }

    void Begin(Timeline& timeline, const float seconds)
    {
        timeline.Start = Now();
        timeline.Fields = static_cast<u32>(std::round(FieldsIn(seconds)));
        timeline.IsBegun = true;
        timeline.IsWall = false;

        NoteMoving();
    }

    void BeginEnvelope(Timeline& timeline, const Move& in, const float holdSeconds, const Move& out)
    {
        Begin(timeline, DurationOf(in) + holdSeconds + DurationOf(out));
    }

    void BeginSwing(Timeline& timeline, const Move& move)
    {
        const float seconds = DurationOf(move);

        if (seconds <= 0.0f)
        {
            Stop(timeline);
            return;
        }

        Begin(timeline, seconds);
    }

    void Restart(Timeline& timeline)
    {
        timeline.Start = Now();
        timeline.Fields = 0;
        timeline.IsBegun = true;
        timeline.IsWall = false;
    }

    void RestartWall(Timeline& timeline)
    {
        timeline.Start = WallNow();
        timeline.Fields = 0;
        timeline.IsBegun = true;
        timeline.IsWall = true;
    }

    void Stop(Timeline& timeline)
    {
        timeline = Timeline{};
    }

    bool IsRunning(const Timeline& timeline)
    {
        const bool isOpen = IsSpanOpen(timeline);

        if (isOpen) NoteMoving();
        return isOpen;
    }

    bool IsOpen(const Timeline& timeline)
    {
        return IsSpanOpen(timeline);
    }

    bool IsDone(const Timeline& timeline)
    {
        return timeline.IsBegun && timeline.Fields > 0 && !IsSpanOpen(timeline);
    }

    float ProgressOf(const Timeline& timeline)
    {
        if (!timeline.IsBegun || timeline.Fields == 0) return 1.0f;
        if (!IsRunning(timeline)) return 1.0f;

        return static_cast<float>(Now() - timeline.Start) / static_cast<float>(timeline.Fields);
    }

    float EnvelopeOf(const Timeline& timeline, const Move& in, const float holdSeconds, const Move& out)
    {
        if (!IsSpanOpen(timeline)) return 0.0f;

        const float seconds = SecondsOf(timeline);
        const float inSeconds = DurationOf(in);
        const float outSeconds = DurationOf(out);
        const float outStart = inSeconds + holdSeconds;

        if (seconds < inSeconds)
        {
            NoteMoving();
            return Ease(in.Ease, seconds / inSeconds);
        }

        if (seconds < outStart || outSeconds <= 0.0f) return 1.0f;

        NoteMoving();
        return 1.0f - Ease(out.Ease, std::min((seconds - outStart) / outSeconds, 1.0f));
    }

    void NoteEnvelope(const Timeline& timeline, const Move& in, const float holdSeconds, const Move& out)
    {
        (void)EnvelopeOf(timeline, in, holdSeconds, out);
    }

    float SwingOf(const Timeline& timeline, const Move& move)
    {
        return Swing(move.Ease, ProgressOf(timeline));
    }

    float SecondsOf(const Timeline& timeline)
    {
        if (!timeline.IsBegun) return 0.0f;

        const Field present = timeline.IsWall ? WallNow() : Now();

        return SecondsIn(static_cast<float>(present - timeline.Start));
    }
}
