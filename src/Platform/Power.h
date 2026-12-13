#pragma once

namespace Platform
{
    // Asks the CD/DVD controller to switch the console off. Returns false if the controller did not accept the command.
    // Call it on the worker thread, after the CD/DVD library has started.
    [[nodiscard]] bool PowerOffConsole();
} // namespace Platform
