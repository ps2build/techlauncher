#include "Platform/Exec.h"

#include <elf-loader.h>
#include <iopcontrol.h>
#include <kernel.h>
#include <libcdvd.h>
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
        // The IOP modules of the launcher poll the drive and the SIO2. The reset ends them, so the drive is idle when
        // the kernel takes it.
        SifInitRpc(0);

        while (!SifIopReset("", 0))
        {
        }

        while (!SifIopSync())
        {
        }

        SifInitRpc(0);
        sceCdInit(SCECdINIT);
        sceCdDiskReady(0);
        sceCdInit(SCECdEXIT);

        char* args[] = {const_cast<char*>(program)};
        if (isPs1) LoadExecPS2("rom0:PS1DRV", 1, args);

        LoadExecPS2(program, 0, nullptr);
    }
}
