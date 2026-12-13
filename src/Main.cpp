#include "Core/Log.h"
#include "Gs/Display.h"
#include "Gs/DrawList.h"
#include "Gs/Vif1Channel.h"
#include "Launch/Launch.h"
#include "Motion/Clock.h"
#include "Platform/BootTimer.h"
#include "Platform/Iop.h"
#include "Platform/Pad.h"
#include "Platform/Thread.h"
#include "Platform/Vblank.h"
#include "Storage/AppCacheStore.h"
#include "Storage/Config.h"
#include "Storage/InputScriptLoad.h"
#include "Storage/Monitor.h"
#include "Storage/Path.h"
#include "Storage/Worker.h"
#include "Ui/Backdrop.h"
#include "Ui/Fonts.h"
#include "Ui/FrameDirty.h"
#include "Ui/Shell.h"

#include <memory>

namespace
{
    std::unique_ptr<Gs::DrawList> drawList;

    // The IOP has the controller modules only. The worker loads the memory card and USB modules after the first frame.
    void StartPlatform()
    {
        Platform::ResetIop();
        Platform::MarkBoot(Platform::Milestone::IOP_RESET_DONE);

        Platform::LoadControllerModules();
        Platform::SetCurrentPriority(Platform::FRAME_PRIORITY);
        Platform::StartVblankSignal();
        Platform::StartPad();
    }

    void StartVideo()
    {
        drawList = std::make_unique<Gs::DrawList>();
        Gs::StartVif1();
        Gs::StartDisplay(*drawList);
        Motion::SetFieldRate(Gs::FIELDS_PER_SECOND);
        Platform::MarkBoot(Platform::Milestone::GS_READY);
    }

    // Returns only if the program did not start.
    void LaunchChosenProgram(Ui::ShellState& shell, Ui::FrameDirty& dirty)
    {
        Launch::StartProgram(shell.Launch.CStr(), *drawList);
        Ui::ResumeShell(shell);
        dirty.Invalidate();
    }

    void DrawFrame(const Ui::ShellState& shell, const Ui::Fonts& fonts, const u32 bufferIndex)
    {
        drawList->Begin(bufferIndex);
        Ui::DrawShell(*drawList, shell, fonts);
        drawList->Submit();
    }

    // Show the buffer only after the VIF1 and the GIF have taken the whole chain.
    void ShowFrame(const u32 bufferIndex)
    {
        Gs::WaitFrameIdle();
        Platform::WaitVblank();
        Gs::ShowBuffer(bufferIndex);
    }

    // The boot device is the device of the program. A program without a device is ready when the worker has booted.
    bool IsBootDeviceReady(const char* const program)
    {
        Storage::DeviceId device = Storage::DeviceId::MEMORY_CARD_1;
        if (program == nullptr || !Storage::FindDevice(program, device)) return Storage::IsWorkerBooted();

        return Storage::IsReadable(Storage::StateOf(device));
    }

    void MarkBootProgress(const char* const program, const bool isShown)
    {
        if (isShown) Platform::MarkBoot(Platform::Milestone::FIRST_FRAME);
        if (Platform::IsPadReady()) Platform::MarkBoot(Platform::Milestone::INPUT_READY);
        if (Storage::IsWorkerBooted() && IsBootDeviceReady(program)) Platform::MarkBoot(Platform::Milestone::BOOT_DEVICE_READY);

        Platform::ReportBoot();
    }
}

int main(const int argc, char** const argv)
{
    Platform::StartBootTimer();
    StartPlatform();
    StartVideo();

    const char* const program = argc > 0 ? argv[0] : nullptr;
    const Ui::Fonts fonts = Ui::LoadFonts();
    Ui::LoadBackdrop();
    Storage::StartConfig(program);
    Storage::StartAppCache(program);
    Storage::StartInputScript(program);
    Core::Log("Launcher: Started");

    Ui::ShellState shell;
    Ui::StartShell(shell);
    Ui::FrameDirty dirty;
    u32 backBuffer = 1;
    bool isWorkerStarted = false;

    for (;;)
    {
        Motion::Tick(Platform::TakeElapsedFields());

        const Platform::PadState pad = Platform::ReadPad();
        Ui::UpdateShell(shell, pad);
        if (!shell.Launch.IsEmpty()) LaunchChosenProgram(shell, dirty);

        const bool isDrawn = dirty.NeedsDraw(shell, pad);
        if (isDrawn)
        {
            DrawFrame(shell, fonts, backBuffer);
            ShowFrame(backBuffer);
            backBuffer = (backBuffer + 1) % Gs::BUFFER_COUNT;
        }
        else
        {
            Platform::WaitVblank();
        }

        if (isDrawn && !isWorkerStarted)
        {
            Storage::StartWorker();
            isWorkerStarted = true;
        }

        MarkBootProgress(program, isWorkerStarted);
    }
}
