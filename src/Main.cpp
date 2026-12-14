#include "Core/Log.h"
#include "Gs/Display.h"
#include "Gs/DrawList.h"
#include "Gs/Texture.h"
#include "Gs/VideoFollower.h"
#include "Gs/VideoRequest.h"
#include "Gs/VideoSelect.h"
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
#include "Storage/RomRegion.h"
#include "Storage/Settings.h"
#include "Storage/StoredVideo.h"
#include "Storage/Worker.h"
#include "Ui/Backdrop.h"
#include "Ui/Fonts.h"
#include "Ui/FrameDirty.h"
#include "Ui/IconStore.h"
#include "Ui/Shell.h"

#include <memory>
#include <string_view>

namespace
{
    constexpr u32 TRACE_FRAME_INTERVAL = 120;

    std::unique_ptr<Gs::DrawList> drawList;
    bool isTraced = false;

    // One line for each boot stage of a run with "keep-iop". The lines show how far the boot went on a console.
    void TraceBoot(const char* const stage, const char* const detail = "")
    {
        if (isTraced) Core::Log("Boot: %s%s%s", stage, detail[0] == '\0' ? "" : " ", detail);
    }

    // The IOP has the controller modules only. The worker loads the memory card and USB modules after the first frame.
    // Returns true if the pad started.
    bool StartPlatform(const bool isIopKept)
    {
        if (isIopKept) Platform::KeepIop();
        else Platform::ResetIop();

        Platform::MarkBoot(Platform::Milestone::IOP_RESET_DONE);
        TraceBoot("iop");

        const bool hasPad = Platform::LoadControllerModules();
        Platform::SetCurrentPriority(Platform::FRAME_PRIORITY);
        Platform::StartVblankSignal();

        if (hasPad) Platform::StartPad();
        else Core::Log("Launcher: The controller modules did not start, the pad is off");

        TraceBoot("pad");

        return hasPad;
    }

    void StartVideo(const Gs::VideoModeId id)
    {
        drawList = std::make_unique<Gs::DrawList>();
        Gs::StartVif1();
        TraceBoot("vif1");

        Gs::StartDisplay(*drawList, id);
        Motion::SetFieldRate(Gs::ModeOf(id).FieldsPerSecond);
        Platform::MarkBoot(Platform::Milestone::GS_READY);
        TraceBoot("display", Gs::ModeOf(id).Name.data());
    }

    // The config file of a program on "host:" gives the picture position, and the mode if `isModeGiven` is false.
    // The read must come before the IOP reset, because the reset removes the "host:" device of a network loader.
    // The picture is on screen before the read.
    void ShowStoredDisplay(const char* const program, const bool isModeGiven)
    {
        Storage::Settings stored;

        if (!Storage::ReadStoredDisplay(program, stored)) return;

        Gs::SetPicturePosition({stored.Position.X, stored.Position.Y});

        if (isModeGiven || stored.Video == Gs::ActiveModeId()) return;

        const Gs::VideoModeId id = stored.Video;

        Gs::SwitchDisplay(*drawList, id);
        Motion::SetFieldRate(Gs::ModeOf(id).FieldsPerSecond);
        TraceBoot("display", Gs::ModeOf(id).Name.data());
    }

    // The worker reads the region. A run without the worker takes the NTSC region.
    Gs::ConsoleRegion RegionOf(const bool isWorkerUsed)
    {
        if (!isWorkerUsed) return Gs::ConsoleRegion::NTSC;
        if (!Storage::IsRomRegionPublished()) return Gs::ConsoleRegion::PENDING;

        return Storage::PublishedRomRegion() == Storage::RomRegion::EUROPE ? Gs::ConsoleRegion::PAL
                                                                          : Gs::ConsoleRegion::NTSC;
    }

    // Returns only if the program did not start.
    void LaunchChosenProgram(Ui::ShellState& shell, Ui::FrameDirty& dirty, const Launch::Services& services)
    {
        Launch::StartProgram(shell.Launch.CStr(), *drawList, services);
        Gs::RestoreTextures();
        Ui::ForgetIconTextures();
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

    const Gs::BootOptions options = Gs::ParseBootArguments(argc, argv);
    const char* const program = argc > 0 ? argv[0] : nullptr;
    isTraced = options.KeepIop;

    StartVideo(options.HasMode ? options.Mode : Gs::DEFAULT_VIDEO_MODE);
    if (program != nullptr) ShowStoredDisplay(program, options.HasMode);

    const Launch::Services services{!options.KeepIop, StartPlatform(options.KeepIop)};

    const Ui::Fonts fonts = Ui::LoadFonts();
    TraceBoot("fonts");

    Ui::LoadBackdrop();
    TraceBoot("backdrop");

    Storage::StartConfig(program);
    Storage::StartAppCache(program);
    Storage::StartInputScript(program);
    Core::Log("Launcher: Started");

    Ui::ShellState shell;
    Ui::StartShell(shell, !options.KeepIop);
    Ui::FrameDirty dirty;
    Gs::VideoFollower video(options.HasMode);
    u32 backBuffer = 1;
    bool isShown = false;

    for (u32 frame = 0;; frame++)
    {
        Motion::Tick(Platform::TakeElapsedFields());

        if (isTraced && frame % TRACE_FRAME_INTERVAL == 0) Core::Log("Boot: frame %u", static_cast<unsigned>(frame));

        const Platform::PadState read = Platform::ReadPad();
        const Gs::VideoUpdate update = video.Update(*drawList, read, RegionOf(!options.KeepIop), shell.Settings.IsAskingVideo);
        const Platform::PadState pad = update.UsedButtons ? Platform::PadState() : read;

        Ui::UpdateShell(shell, pad);
        if (!shell.Launch.IsEmpty()) LaunchChosenProgram(shell, dirty, services);

        if (update.Switched)
        {
            backBuffer = 1;
            dirty.Invalidate();
        }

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

        if (isDrawn && !isShown)
        {
            isShown = true;
            if (!options.KeepIop || options.RunsStorage) Storage::StartWorker();
        }

        MarkBootProgress(program, isShown);
    }
}
