#include "Platform/BootTimeline.h"
#include "Platform/Deadline.h"
#include "Platform/DirtyGate.h"

#include <cstdio>

namespace
{
    int failures = 0;
    int checks = 0;

    void Check(const bool condition, const char* const text, const int line)
    {
        checks++;
        if (condition) return;

        failures++;
        std::printf("FAIL line %d: %s\n", line, text);
    }

#define CHECK(condition) Check((condition), #condition, __LINE__)

    using Platform::BootTimeline;
    using Platform::Milestone;
    using Platform::TICKS_PER_MILLISECOND;

    void TestTimelineBasic()
    {
        BootTimeline timeline;
        timeline.Start(1000);
        timeline.Mark(Milestone::IOP_RESET_DONE, 1000 + 120 * TICKS_PER_MILLISECOND);
        timeline.Mark(Milestone::GS_READY, 1000 + 150 * TICKS_PER_MILLISECOND);

        CHECK(timeline.MillisecondsOf(Milestone::IOP_RESET_DONE) == 120);
        CHECK(timeline.MillisecondsOf(Milestone::GS_READY) == 150);
        CHECK(!timeline.IsMarked(Milestone::FIRST_FRAME));
        CHECK(!timeline.IsComplete());
    }

    void TestTimelineWrap()
    {
        BootTimeline timeline;
        const u32 start = 0xFFFFFFFFu - 100 * TICKS_PER_MILLISECOND;
        timeline.Start(start);
        timeline.Mark(Milestone::IOP_RESET_DONE, start + 300 * TICKS_PER_MILLISECOND);

        CHECK(timeline.MillisecondsOf(Milestone::IOP_RESET_DONE) == 300);

        u32 count = start + 300 * TICKS_PER_MILLISECOND;
        for (int i = 0; i < 40; i++)
        {
            count += 1000 * TICKS_PER_MILLISECOND;
            timeline.Advance(count);
        }

        CHECK(timeline.ElapsedMilliseconds() == 40300);
    }

    void TestStopwatch()
    {
        Platform::Stopwatch watch;
        const u32 start = 0xFFFFFFFFu - 100 * TICKS_PER_MILLISECOND;

        CHECK(watch.ElapsedMillisecondsAt(0) == 0);
        CHECK(watch.ElapsedMillisecondsAt(start) == start / TICKS_PER_MILLISECOND);

        Platform::Stopwatch wrapped;
        u32 count = start;
        CHECK(wrapped.ElapsedMillisecondsAt(count) == start / TICKS_PER_MILLISECOND);

        const u64 base = wrapped.ElapsedMillisecondsAt(count);
        for (int i = 0; i < 14; i++)
        {
            count += 1000 * TICKS_PER_MILLISECOND;
            (void)wrapped.ElapsedMillisecondsAt(count);
        }

        CHECK(wrapped.ElapsedMillisecondsAt(count) == base + 14000);
    }

    void TestTimelineFirstMarkWins()
    {
        BootTimeline timeline;
        timeline.Start(0);
        timeline.Mark(Milestone::GS_READY, 10 * TICKS_PER_MILLISECOND);
        timeline.Mark(Milestone::GS_READY, 50 * TICKS_PER_MILLISECOND);

        CHECK(timeline.MillisecondsOf(Milestone::GS_READY) == 10);
        CHECK(timeline.ElapsedMilliseconds() == 50);
    }

    void TestTimelineComplete()
    {
        BootTimeline timeline;
        timeline.Start(0);

        for (usize i = 0; i < Platform::MILESTONE_COUNT; i++)
        {
            CHECK(!timeline.IsComplete());
            timeline.Mark(static_cast<Milestone>(i), static_cast<u32>(i) * TICKS_PER_MILLISECOND);
        }

        CHECK(timeline.IsComplete());
    }

    void TestGate()
    {
        Platform::DirtyGate gate;

        CHECK(gate.ShouldDraw(false));
        CHECK(gate.ShouldDraw(false));
        CHECK(!gate.ShouldDraw(false));
        CHECK(!gate.ShouldDraw(false));

        CHECK(gate.ShouldDraw(true));
        CHECK(gate.ShouldDraw(false));
        CHECK(!gate.ShouldDraw(false));

        gate.Invalidate();
        CHECK(gate.ShouldDraw(false));
        CHECK(gate.ShouldDraw(true));
        CHECK(gate.ShouldDraw(false));
        CHECK(!gate.ShouldDraw(false));
    }
}

int main()
{
    TestStopwatch();
    TestTimelineBasic();
    TestTimelineWrap();
    TestTimelineFirstMarkWins();
    TestTimelineComplete();
    TestGate();

    std::printf("%d checks, %d failures\n", checks, failures);
    return failures == 0 ? 0 : 1;
}
