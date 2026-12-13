#include "Platform/Iop.h"

#include "Core/Log.h"
#include "Core/Types.h"

#include <iopcontrol.h>
#include <kernel.h>
#include <loadfile.h>
#include <sbv_patches.h>
#include <sifrpc.h>

#include <fcntl.h>
#include <unistd.h>

#include "bdm_irx.h"
#include "bdmfs_fatfs_irx.h"
#include "iomanx_irx.h"
#include "mmceman_irx.h"
#include "monitor_irx.h"
#include "poweroff_irx.h"
#include "usbd_irx.h"
#include "usbmass_bd_irx.h"

namespace Platform
{
    namespace
    {
        bool LoadRomModule(const char* const path)
        {
            const i32 id = SifLoadModule(path, 0, nullptr);
            if (id < 0)
            {
                Core::Log("Iop: Failed to load %s (%d)", path, static_cast<int>(id));
                return false;
            }

            return true;
        }

        bool LoadEmbeddedModule(const char* const name, unsigned char* const image, const u32 size)
        {
            i32 result = 0;
            const i32 id = SifExecModuleBuffer(image, size, 0, nullptr, &result);

            // A module that returns 1 from its start function removed itself.
            if (id < 0 || result == 1)
            {
                Core::Log("Iop: Failed to start %s (id %d, result %d)", name, static_cast<int>(id),
                          static_cast<int>(result));
                return false;
            }

            return true;
        }

        // File I/O binds to the IOP on the first call. Two threads that make that first call together corrupt the bind.
        // Call this function before a second thread starts.
        void BindFileIo()
        {
            const int file = open("rom0:ROMVER", O_RDONLY);
            if (file < 0)
            {
                Core::Log("Iop: Failed to open rom0:ROMVER");
                return;
            }

            close(file);
        }

        void PatchIop()
        {
            // The IOP rejects SifExecModuleBuffer until this patch is applied.
            if (sbv_patch_enable_lmb() != 0) Core::Log("Iop: Failed to enable module loads from memory");

            // The remove call of the file service on the IOP also makes a folder with the name of the file.
            if (sbv_patch_fileio() != 0) Core::Log("Iop: Failed to patch the file service");

            // The ELF loader library needs this patch before it loads a program.
            if (sbv_patch_disable_prefix_check() != 0) Core::Log("Iop: Failed to disable the module prefix check");
        }
    }

    void ResetIop()
    {
        SifInitRpc(0);

        while (!SifIopReset("", 0))
        {
        }

        while (!SifIopSync())
        {
        }

        SifInitRpc(0);
        SifLoadFileInit();
        BindFileIo();
        PatchIop();
    }

    void KeepIop()
    {
        SifInitRpc(0);
        SifLoadFileInit();
        BindFileIo();
        PatchIop();
    }

    bool LoadControllerModules()
    {
        const bool isManagerLoaded = LoadRomModule("rom0:SIO2MAN");
        const bool isPadLoaded = LoadRomModule("rom0:PADMAN");

        return isManagerLoaded && isPadLoaded;
    }

    void LoadMemoryCardModules()
    {
        LoadRomModule("rom0:MCMAN");
    }

    void LoadPowerModule()
    {
        LoadEmbeddedModule("poweroff", poweroff_irx, size_poweroff_irx);
    }

    void LoadFileManagerModule()
    {
        LoadEmbeddedModule("iomanx", iomanx_irx, size_iomanx_irx);
    }

    void LoadMmceModule()
    {
        LoadEmbeddedModule("mmceman", mmceman_irx, size_mmceman_irx);
    }

    void LoadUsbModules()
    {
        LoadEmbeddedModule("usbd", usbd_irx, size_usbd_irx);
        LoadEmbeddedModule("bdm", bdm_irx, size_bdm_irx);
        LoadEmbeddedModule("bdmfs_fatfs", bdmfs_fatfs_irx, size_bdmfs_fatfs_irx);
        LoadEmbeddedModule("usbmass_bd", usbmass_bd_irx, size_usbmass_bd_irx);
    }

    bool LoadMonitorModule()
    {
        return LoadEmbeddedModule("monitor", monitor_irx, size_monitor_irx);
    }
}
