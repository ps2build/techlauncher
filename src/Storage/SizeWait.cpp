#include "Storage/SizeWait.h"

extern "C"
{
#include "DeviceState.h"
}

namespace Storage
{
    static_assert(SIZE_START_LIMIT_MS >= MONITOR_REFRESH_WINDOW_MS + 500, "The start limit must end after the window.");

    SizeWaitResult StepSizeWait(SizeWait& wait, const monitor_slot& slot, const u32 waitedMs)
    {
        if (slot.size_token == wait.Token)
        {
            if (slot.size_phase == MONITOR_SIZE_DONE) return SizeWaitResult::DONE;

            if (slot.size_phase == MONITOR_SIZE_STARTED && !wait.IsStarted)
            {
                wait.IsStarted = true;
                wait.StartedAtMs = waitedMs;
            }
        }

        if (!wait.IsStarted) return waitedMs >= SIZE_START_LIMIT_MS ? SizeWaitResult::NOT_STARTED : SizeWaitResult::WAITING;

        return waitedMs - wait.StartedAtMs >= SIZE_DONE_LIMIT_MS ? SizeWaitResult::TOO_LONG : SizeWaitResult::WAITING;
    }

    u32 NextSizeToken(const u32 previous)
    {
        const u32 next = previous + 1;
        return next == 0 ? 1 : next;
    }
}
