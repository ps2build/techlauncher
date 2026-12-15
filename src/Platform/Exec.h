#pragma once

#include "Core/Types.h"

namespace Platform
{
    // Starts the program in the ELF file at `path`. The program gets `path` as argument 0, then the `argc` arguments in
    // `argv`.
    // Returns only if the start failed before the point of no return. The value is the loader error code.
    [[nodiscard]] i32 StartElfProgram(const char* path, i32 argc, char** argv);

    // Resets the IOP to the ROM modules and starts `program` on the disc, for example "cdrom0:\SLUS_200.62;1". A PS1
    // program starts through the PS1 driver of the ROM. Does not return.
    [[noreturn]] void StartDiscProgram(const char* program, bool isPs1);
}
