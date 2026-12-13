#include "Platform/Exec.h"

#include <elf-loader.h>

namespace Platform
{
    i32 StartElfProgram(const char* const path, const i32 argc, char** const argv)
    {
        // The loader sets argument 0 to the path.
        return LoadELFFromFile(path, argc, argv);
    }
}
