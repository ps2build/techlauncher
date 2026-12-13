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
    // The power service switches the network adapter off before the console, and reports the power button.
    void LoadPowerModule();

    // iomanX loads before the USB and MMCE drivers. With it, the ROM ioman gives every device in its own entry layout.
    void LoadFileManagerModule();

    // The MMCE driver needs SIO2MAN, MCMAN and iomanX. It shares the SIO2 bus with the pads only through the lock of
    // a SIO2MAN newer than 1.1, thus the controller and card modules come from the SDK, not from the ROM.
    void LoadMmceModule();

    void LoadDiscModule();

    void LoadUsbModules();

    // The memory card, disc and USB modules must be on the IOP. Returns false if the module did not start.
    [[nodiscard]] bool LoadMonitorModule();
}
