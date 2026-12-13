#pragma once

namespace Platform
{
    void ResetIop();
    void LoadControllerModules();
    void LoadMemoryCardModules();
    void LoadUsbModules();

    // The memory card and USB modules must be on the IOP. Returns false if the module did not start.
    [[nodiscard]] bool LoadMonitorModule();
}
