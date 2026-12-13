#pragma once

#include "Launch/ElfCheck.h"

#include <string_view>

namespace Storage
{
    enum class LaunchCheckState : u8
    {
        IDLE,
        RUNNING,
        DONE,
    };

    // The frame thread calls these functions.

    // Asks the worker to open the ELF file at `path` and check its headers. A request replaces the result of the last
    // check.
    void RequestLaunchCheck(std::string_view path);

    [[nodiscard]] LaunchCheckState StateOfLaunchCheck();

    // The result of the last check. It has a meaning only if the state is `DONE`.
    [[nodiscard]] Launch::ElfCheckResult ResultOfLaunchCheck();

    // True from the request until `ClearLaunchCheck`. The worker keeps long work back while this is true.
    [[nodiscard]] bool IsLaunchCheckPending();

    // Sets the state to `IDLE`.
    void ClearLaunchCheck();

    // The worker thread calls this function one time for each tick. It does the check that the frame thread asked for.
    void ServiceLaunchCheck();
}
