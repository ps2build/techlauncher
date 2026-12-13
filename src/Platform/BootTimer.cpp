#include "Platform/BootTimer.h"

#include "Core/Log.h"

namespace Platform
{
    namespace
    {
        constexpr u64 REPORT_LIMIT_MILLISECONDS = 20000;

        BootTimeline timeline;
        bool isReported = false;

        u32 ReadCount()
        {
            u32 count = 0;
            __asm__ volatile("mfc0 %0, $9" : "=r"(count));
            return count;
        }

        void PrintTimeline()
        {
            for (usize i = 0; i < MILESTONE_COUNT; i++)
            {
                const Milestone milestone = static_cast<Milestone>(i);

                if (timeline.IsMarked(milestone))
                {
                    Core::Log("Boot: %s at %u ms", NameOf(milestone), static_cast<unsigned>(timeline.MillisecondsOf(milestone)));
                    continue;
                }

                Core::Log("Boot: %s not reached", NameOf(milestone));
            }
        }
    }

    void StartBootTimer()
    {
        timeline.Start(ReadCount());
    }

    void MarkBoot(const Milestone milestone)
    {
        timeline.Mark(milestone, ReadCount());
    }

    void ReportBoot()
    {
        if (isReported) return;

        timeline.Advance(ReadCount());
        if (!timeline.IsComplete() && timeline.ElapsedMilliseconds() < REPORT_LIMIT_MILLISECONDS) return;

        isReported = true;
        PrintTimeline();
    }
}
