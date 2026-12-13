#pragma once

#include "Core/Types.h"

namespace Platform
{
    void StartVblankSignal();

    // Removes the interrupt handler and the semaphore. Call `StartVblankSignal` to start the signal again.
    void StopVblankSignal();

    // Blocks the calling thread until the next vertical blank starts.
    void WaitVblank();

    // The number of vertical blanks since the last call. The frame thread calls it one time for each loop.
    [[nodiscard]] u32 TakeElapsedFields();
}
