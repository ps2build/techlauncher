#pragma once

namespace Platform
{
    using PowerButtonHandler = void (*)();

    // Starts the power service of the IOP. The service calls `onButton` on its own thread when the power button of the
    // console is pressed. Call it on the worker thread, after `LoadPowerModule`.
    void StartPowerService(PowerButtonHandler onButton);

    // Switches the network adapter and then the console off. Returns only if the console stayed on.
    void PowerOffConsole();
} // namespace Platform
