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

        NoteMoving();
    }

    void Restart(Timeline& timeline)
    {
        timeline.Start = Now();
        timeline.Fields = 0;
        timeline.IsBegun = true;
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

    float SecondsOf(const Timeline& timeline)
    {
        if (!timeline.IsBegun) return 0.0f;

        return SecondsIn(static_cast<float>(Now() - timeline.Start));
    }
}
