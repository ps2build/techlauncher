#pragma once

namespace Platform
{
    void StartVblankSignal();

    // Removes the interrupt handler and the semaphore. Call `StartVblankSignal` to start the signal again.
    void StopVblankSignal();

    // Blocks the calling thread until the next vertical blank starts.
    void WaitVblank();
}
