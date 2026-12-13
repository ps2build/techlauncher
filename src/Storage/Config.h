#pragma once

#include <string_view>

namespace Storage
{
    inline constexpr std::string_view CONFIG_FILE_NAME = "launcher.cfg";

    // Sets the config file "launcher.cfg" in the folder of the program, from `program`, the first argument of the
    // program. The device can be any device. If `program` is missing or has no device prefix, the pins stay in memory
    // and nothing is written. Call this function before `StartWorker`.
    void StartConfig(const char* program);

    // The worker thread calls this function. It reads the file when the device of the file is ready. If the device is
    // not a device of the monitor, it reads the file at once and tries up to 3 times if the file is missing. The file
    // is missing only if the device says that it does not exist. After another read error the file is not read: no
    // pins come from it and nothing is written to it until a later read works. The worker tries again after 1 s, then
    // after 2 s, 4 s and 8 s, and then every 8 s. A device of the monitor also ends the wait when it is ready again
    // after it was not ready. It writes the file after the pins changed, and tries again in the same way after a
    // failed write. A failure streak logs one message.
    void ServiceConfig();

    // The worker thread calls this function before it reports that it is idle. It writes the pins that the frame
    // thread sent, once and without a wait, if the file was read. A program launch needs this.
    void FlushConfig();

    // The frame thread calls this function one time for each frame. It takes the pins that the worker read, and it
    // sends the pins to the worker after they changed.
    void UpdateConfig();

    // True when the pins of the file are in the pin list, or if the file is not used.
    [[nodiscard]] bool IsConfigLoaded();
}
