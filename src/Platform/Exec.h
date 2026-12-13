#pragma once

#include "Core/Types.h"

namespace Platform
{
    // Starts the program in the ELF file at `path`. The program gets `path` as argument 0, then the `argc` arguments in
    // `argv`.
    // Returns only if the start failed before the point of no return. The value is the loader error code.
    [[nodiscard]] i32 StartElfProgram(const char* path, i32 argc, char** argv);
}
