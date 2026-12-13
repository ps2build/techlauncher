#pragma once

#include "Gs/DrawList.h"

namespace Launch
{
    // Starts the program in the ELF file at `path` and does not return. The caller has checked the file with
    // `RequestLaunchCheck`. Returns only if the program did not start. The launcher then runs as before. `list` is used to clear the display.
    void StartProgram(const char* path, Gs::DrawList& list);
}
