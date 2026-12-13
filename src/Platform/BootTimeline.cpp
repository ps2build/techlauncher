#include "Platform/BootTimeline.h"

namespace Platform
{
    const char* NameOf(const Milestone milestone)
    {
        switch (milestone)
        {
        case Milestone::IOP_RESET_DONE: return "iop reset done";
        case Milestone::GS_READY: return "gs ready";
        case Milestone::FIRST_FRAME: return "first frame";
        case Milestone::INPUT_READY: return "input ready";
        case Milestone::BOOT_DEVICE_READY: return "boot device ready";
        case Milestone::COUNT: break;
        }

        return "";
    }

    void BootTimeline::Start(const u32 count)
    {
        *this = BootTimeline();
        _lastCount = count;
    }

    void BootTimeline::Advance(const u32 count)
    {
        _elapsedTicks += static_cast<u32>(count - _lastCount);
        _lastCount = count;
    }

    void BootTimeline::Mark(const Milestone milestone, const u32 count)
    {
        Advance(count);

        const usize index = static_cast<usize>(milestone);
        if (_isMarked[index]) return;

        _isMarked[index] = true;
        _markTicks[index] = _elapsedTicks;
    }

    bool BootTimeline::IsComplete() const
    {
        for (usize i = 0; i < MILESTONE_COUNT; i++)
        {
            if (!_isMarked[i]) return false;
        }

        return true;
    }

    u64 BootTimeline::MillisecondsOf(const Milestone milestone) const
    {
        return _markTicks[static_cast<usize>(milestone)] / TICKS_PER_MILLISECOND;
    }
}
