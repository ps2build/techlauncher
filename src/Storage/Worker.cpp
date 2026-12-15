#include "Storage/Worker.h"

#include "Core/Types.h"
#include "Platform/Clock.h"
#include "Platform/Event.h"
#include "Platform/Iop.h"
#include "Platform/Power.h"
#include "Platform/Thread.h"

#include "Storage/AppCacheStore.h"
#include "Storage/AppDiscovery.h"
#include "Storage/Config.h"
#include "Storage/ConsoleInfo.h"
#include "Storage/Directory.h"
#include "Storage/DiscInfo.h"
#include "Storage/FileOps.h"
#include "Storage/HexRead.h"
#include "Storage/IconRead.h"
#include "Storage/InputScriptLoad.h"
#include "Storage/LaunchCheck.h"
#include "Storage/Monitor.h"
#include "Storage/RomVersion.h"

namespace Storage
{
    namespace
    {
        constexpr u32 TICK_MILLISECONDS = 20;
        constexpr u32 TICKS_PER_PROBE = 50;
        constexpr u32 TICKS_PER_CLOCK_READ = 100;

        alignas(16) u8 workerStack[64 * 1024];
        i32 workerThread = Platform::NO_THREAD;

        // The frame thread and the worker thread share these flags. The threads share one core, and a flag is one byte.
        volatile bool isPauseRequested = false;
        volatile bool isBooted = false;

        // The worker signals `idleEvent` when it holds for a launch. `ResumeWorker` signals `resumeEvent`.
        Platform::Event idleEvent;
        Platform::Event resumeEvent;

        // The memory card modules come before the USB modules. The modules stay on the IOP when the worker restarts.
        void LoadDeviceModules()
        {
            if (isBooted) return;

            Platform::LoadPowerModule();
            Platform::StartPowerService(RequestPowerOff);

            Platform::LoadMemoryCardModules();
            Platform::LoadFileManagerModule();
            Platform::LoadMmceModule();

            Platform::LoadDiscModule();
            Platform::LoadUsbModules();
            (void)StartMonitor();
            isBooted = true;
        }

        // Called between two ticks, when the worker does no device work. A launch stops the worker after the pause,
        // thus the worker writes the pins that it did not write yet before it reports that it is idle.
        void HoldWhilePaused()
        {
            if (!isPauseRequested) return;

            StopFileOperationForLaunch();
            FlushAppCacheForLaunch();
            StopAppCacheForLaunch();
            FlushConfig();
            idleEvent.Signal();
            resumeEvent.Wait();
        }

        void RunWorker(void*)
        {
            ReadRomRegion();
            Platform::StartClock();
            LoadDeviceModules();

            for (u32 tick = 0;; tick++)
            {
                ServiceLateSize();
                if (tick % TICKS_PER_PROBE == 0) ServiceMonitor();
                if (tick % TICKS_PER_CLOCK_READ == 0) Platform::ReadClock();

                ServiceLaunchCheck();
                ServiceDiscInfo();
                ServiceConfig();
                ServiceInputScript();
                ServiceAppDiscovery();
                ServiceListingRequest();
                ServiceFileOperation();
                ServiceHexRead();
                ServiceIconRead();
                ServiceConsoleInfo();
                ServicePowerOff();
                Platform::SleepMilliseconds(TICK_MILLISECONDS);
                HoldWhilePaused();
            }
        }
    }

    void StartWorker()
    {
        isPauseRequested = false;
        idleEvent.Reset();
        resumeEvent.Reset();
        workerThread = Platform::StartThread(RunWorker, nullptr, workerStack, Platform::WORKER_PRIORITY);
    }

    void StopWorker()
    {
        if (workerThread == Platform::NO_THREAD) return;

        Platform::StopThread(workerThread);
        workerThread = Platform::NO_THREAD;
        isPauseRequested = false;
    }

    void PauseWorker()
    {
        if (workerThread == Platform::NO_THREAD) return;

        isPauseRequested = true;
        idleEvent.Wait();
    }

    bool IsWorkerPauseRequested()
    {
        return isPauseRequested;
    }

    void ResumeWorker()
    {
        if (workerThread == Platform::NO_THREAD) return;

        isPauseRequested = false;
        resumeEvent.Signal();
    }

    bool IsWorkerBooted()
    {
        return isBooted;
    }
}
