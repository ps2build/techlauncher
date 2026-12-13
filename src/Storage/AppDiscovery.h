#pragma once

#include "Launch/ElfCheck.h"
#include "Storage/Device.h"

#include <string_view>

namespace Storage
{
    struct AppScanProgress
    {
        bool IsScanning = false;

        // The device that the worker reads. Do not use this value if `IsScanning` is false.
        DeviceId Device = DeviceId::MEMORY_CARD_1;

        // The number of folders that the worker opened in this scan.
        u32 Folders = 0;
    };

    // The worker thread calls this function. It does a small part of the work in each tick: it reads the cache file,
    // shows the cached programs of a device that becomes ready, walks the device in the background, corrects the list
    // while the walk goes on, and writes the cache file when the programs changed. It publishes the new catalogue.
    void ServiceAppDiscovery();

    // The worker thread calls this function when a launch pause is requested. It lets a running write of the cache file
    // end. If no walk is left and the cache differs from the file, it writes the file and waits for the end of the
    // write. It writes nothing if the cache is the same as the file.
    void FlushAppCacheForLaunch();

    // The worker thread calls this function. The walk of the device starts again. The programs stay in the catalogue
    // until the new walk replaces them.
    void RequestAppRescan(DeviceId device);

    // The worker thread calls this function after the check of a program before its launch. If the file did not open,
    // the program is marked missing and the device is walked again. If the file is there, the entry gets the size and
    // the date of the file as it is now.
    void NoteLaunchCheck(std::string_view path, Launch::ElfCheckResult result);

    // The frame thread can call these functions. They do not wait for the worker.
    [[nodiscard]] AppScanProgress ProgressOfAppScan();

    // True if the last walk of the device stopped at a limit and did not find every program.
    [[nodiscard]] bool IsPartlyScanned(DeviceId device);
}
