#pragma once

#include "Core/Types.h"

#include <span>

namespace Platform
{
    // A smaller number is a higher priority. The frame thread must stay above every worker.
    inline constexpr i32 FRAME_PRIORITY = 30;
    inline constexpr i32 WORKER_PRIORITY = 40;

    using ThreadEntry = void (*)(void* argument);

    void SetCurrentPriority(i32 priority);

    inline constexpr i32 NO_THREAD = -1;

    // Returns the thread ID, or `NO_THREAD` if the thread did not start. `stack` must stay valid while the thread runs.
    [[nodiscard]] i32 StartThread(ThreadEntry entry, void* argument, std::span<u8> stack, i32 priority);

    // Ends the thread at once and releases it. The thread must not hold a lock or an open file.
    void StopThread(i32 thread);

    void SleepMilliseconds(u32 milliseconds);
}
