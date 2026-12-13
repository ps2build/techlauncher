#pragma once

#include "Gs/DrawList.h"

namespace Launch
{
    // The services that the launcher started. A failed launch starts the same services again.
    struct Services
    {
        bool IsWorkerUsed = true;
        bool HasPad = true;
    };

    // Starts the program in the ELF file at `path` and does not return. The caller has checked the file with
    // `RequestLaunchCheck`. Returns only if the program did not start. The launcher then runs as before. `list` is used to clear the display.
    void StartProgram(const char* path, Gs::DrawList& list, const Services& services);
}
