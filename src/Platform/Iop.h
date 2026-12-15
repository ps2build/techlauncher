#pragma once

namespace Platform
{
    // Resets the IOP and applies the patches that the module loads need. Any module that the loader of the program put on
    // the IOP is gone after the call, also the "host:" device of a network loader.
    void ResetIop();

    // Starts the file and module services of the IOP that runs now. Use it instead of `ResetIop` to keep the modules of
    // a network loader. The patches are not applied.
    void KeepIop();

    // Returns false if a module did not start. The pad cannot start then.
    [[nodiscard]] bool LoadControllerModules();

    void LoadMemoryCardModules();

    // The USB driver modules that come before the monitor.
    void LoadUsbBaseModules();

    // The USB file system modules. The monitor must be on the IOP before these modules start, because it records the
    // device "mass" when the file system module adds it.
    void LoadUsbStorageModules();

    // The memory card modules and `LoadUsbBaseModules` must be done. Returns false if the module did not start.
    [[nodiscard]] bool LoadMonitorModule();
}
