#include "Platform/Exec.h"

#include <elf-loader.h>
#include <kernel.h>
#include <sifrpc.h>

namespace Platform
{
    i32 StartElfProgram(const char* const path, const i32 argc, char** const argv)
    {
        // The loader sets argument 0 to the path.
        return LoadELFFromFile(path, argc, argv);
    }

    void StartDiscProgram(const char* const program, const bool isPs1)
    {
        SifExitRpc();

        char* args[] = {const_cast<char*>(program)};
        if (isPs1) LoadExecPS2("rom0:PS1DRV", 1, args);

        LoadExecPS2(program, 0, nullptr);
    }
}
