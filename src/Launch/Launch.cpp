#include "Launch/Launch.h"

#include "Core/Log.h"
#include "Gs/Display.h"
#include "Launch/LaunchArgs.h"
#include "Platform/Exec.h"
#include "Platform/Pad.h"
#include "Platform/Vblank.h"
#include "Storage/LaunchCheck.h"
#include "Storage/Worker.h"

namespace Launch
{
    namespace
    {
        void StopServices(Gs::DrawList& list)
        {
            Platform::StopPad();
            Platform::StopVblankSignal();
            Storage::StopWorker();
            Gs::ClearForNextProgram(list);
        }

        // The disc start resets the IOP, thus there is no way back after `StopServices`.
        void StartDisc(Gs::DrawList& list)
        {
            const DiscBoot boot = Storage::CheckedDiscBoot();
            Core::Log("Launch: Disc program %s", boot.Program.CStr());

            StopServices(list);
            Platform::StartDiscProgram(boot.Program.CStr(), boot.Kind == DiscBootKind::PS1);
        }

        void RestoreServices(const Services& services)
        {
            Gs::ResumeOutput();
            Platform::StartVblankSignal();
            if (services.HasPad) Platform::StartPad();
            if (services.IsWorkerUsed) Storage::StartWorker();
        }
    }

    void StartProgram(const char* const path, Gs::DrawList& list, const Services& services)
    {
        Core::Log("Launch: Starting %s", path);

        Storage::PauseWorker();

        if (Storage::IsDiscLaunch(path))
        {
            StartDisc(list);
            return;
        }

        LaunchArgs args;
        ReadLaunchArgs(path, args);

        StopServices(list);

        const i32 code = Platform::StartElfProgram(path, static_cast<i32>(args.Count), args.Pointers);
        Core::Log("Launch: The loader failed to start %s (%d)", path, static_cast<int>(code));

        RestoreServices(services);
    }
}
