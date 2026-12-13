#pragma once

#include "Core/Types.h"

namespace Platform
{
    enum class Milestone : u8
    {
        IOP_RESET_DONE,
        GS_READY,
        FIRST_FRAME,
        INPUT_READY,
        BOOT_DEVICE_READY,
        COUNT,
    };

    inline constexpr usize MILESTONE_COUNT = static_cast<usize>(Milestone::COUNT);

    // The COP0 Count register of the EE increments at the CPU clock, 294.912 MHz.
    inline constexpr u32 TICKS_PER_MILLISECOND = 294912;

    [[nodiscard]] const char* NameOf(Milestone milestone);

    // The times of the boot milestones, from the Count values that the caller reads. The 32-bit Count wraps after about
    // 14.5 s. The timeline extends it to 64 bits if `Advance` or `Mark` is called at least once in each 14 s.
    // One thread only calls these functions.
    class BootTimeline
    {
    public:
        // `count` is the Count value at the entry of the program. This call sets the time 0.
        void Start(u32 count);

        void Advance(u32 count);

        // Records the first time of `milestone`. A second call for the same milestone does nothing.
        void Mark(Milestone milestone, u32 count);

        [[nodiscard]] bool IsMarked(Milestone milestone) const { return _isMarked[static_cast<usize>(milestone)]; }
        [[nodiscard]] bool IsComplete() const;
        [[nodiscard]] u64 ElapsedMilliseconds() const { return _elapsedTicks / TICKS_PER_MILLISECOND; }
        [[nodiscard]] u64 MillisecondsOf(Milestone milestone) const;

    private:
        u64 _elapsedTicks = 0;
        u64 _markTicks[MILESTONE_COUNT] = {};
        bool _isMarked[MILESTONE_COUNT] = {};
        u32 _lastCount = 0;
    };
}
