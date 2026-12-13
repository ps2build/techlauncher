#include "Launch/Launch.h"

#include "Core/Log.h"
#include "Gs/Display.h"
#include "Launch/LaunchArgs.h"
#include "Platform/Exec.h"
#include "Platform/Pad.h"
#include "Platform/Vblank.h"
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
            Gs::ShowBlack(list);
        }

        void RestoreServices()
        {
            Platform::StartVblankSignal();
            Platform::StartPad();
            Storage::StartWorker();
        }
    }

    void StartProgram(const char* const path, Gs::DrawList& list)
    {
        Core::Log("Launch: Starting %s", path);

        Storage::PauseWorker();

        LaunchArgs args;
        ReadLaunchArgs(path, args);

        StopServices(list);

        const i32 code = Platform::StartElfProgram(path, static_cast<i32>(args.Count), args.Pointers);
        Core::Log("Launch: The loader failed to start %s (%d)", path, static_cast<int>(code));

        RestoreServices();
    }
}
