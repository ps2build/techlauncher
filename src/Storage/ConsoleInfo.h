#pragma once

#include "Storage/ConsoleInfoText.h"

namespace Storage
{
    // The frame thread calls this function one time for each frame. It takes the information that the worker read.
    void UpdateConsoleInfo();

    [[nodiscard]] const ConsoleInfo& CurrentConsoleInfo();

    // The frame thread calls this function. The worker stops the file operation (see `HaltFileOperationForPowerOff`), saves the config, then
    // switches the console off.
    void RequestPowerOff();

    // The worker thread calls these functions one time in each tick. The first call of `ServiceConsoleInfo` reads
    // rom0:ROMVER.
    void ServiceConsoleInfo();
    void ServicePowerOff();
} // namespace Storage
