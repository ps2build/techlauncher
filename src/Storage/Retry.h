#pragma once

#include "Core/Types.h"

namespace Storage
{
    // The first wait after a failure and the longest wait, in worker ticks. A tick is 20 ms: 1 s and 8 s. Each
    // failure in a row doubles the wait.
    inline constexpr u32 RETRY_FIRST_TICKS = 50;
    inline constexpr u32 RETRY_MAX_TICKS = 400;

    // Decides when the worker tries a device operation again after it failed.
    class Retry
    {
    public:
        void Fail();
        void Clear();

        // Call this one time for each tick. Returns true if the operation can run now. After a failure the operation
        // waits for the end of the wait. A device that the monitor knows can also end the wait: it was not ready
        // after the failure and it is ready again. The operation does not run while that device is not ready.
        [[nodiscard]] bool IsDue(bool isDeviceKnown, bool isDeviceReady);

    private:
        bool _isWaiting = false;
        bool _hasDeviceLeft = false;
        u32 _failures = 0;
        u32 _waitTicks = 0;
    };
}
