#include "Core/Log.h"
#include "Gs/ConsoleStandard.h"
#include "Gs/Display.h"
#include "Gs/DrawList.h"
#include "Gs/VideoSelect.h"
#include "Gs/Vif1Channel.h"
#include "Launch/Launch.h"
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
#include "Storage/Settings.h"
#include "Storage/Worker.h"
#include "Ui/Backdrop.h"
#include "Ui/Fonts.h"
#include "Ui/FrameDirty.h"
#include "Ui/Shell.h"

#include <memory>
#include <string_view>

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

    bool IsModeArgument(const int argc, char** const argv)
    {
        Gs::VideoModeId id = Gs::VideoModeId::HD_1080I;

        return argc > 1 && Gs::ModeOfArgument(argv[1], id);
    }

    // The mode of the launch argument, or the default mode.
    Gs::VideoModeId StartModeOf(const int argc, char** const argv)
    {
        Gs::VideoModeId id = Gs::VideoModeId::HD_1080I;

        if (argc > 1 && !Gs::ModeOfArgument(argv[1], id)) id = Gs::VideoModeId::HD_1080I;

        return id;
    }

    void StartVideo(const Gs::VideoModeId id)
    {
        drawList = std::make_unique<Gs::DrawList>();
        Gs::StartVif1();
        Gs::StartDisplay(*drawList, id);
        Platform::MarkBoot(Platform::Milestone::GS_READY);
    }

    // Follows the video mode setting. The mode of the launch argument stays until the user changes the setting: the
    // mode in the config file does not replace it. The buttons of a safe mode change the setting once, when the pad
    // is ready.
    class VideoFollower
    {
    public:
        VideoFollower(const Gs::VideoModeId start, const bool isArgument)
            : _applied(start), _seen(Storage::CurrentSettings().Video), _isArgument(isArgument)
        {
        }

        // Returns true if the output changed to another mode. Both frame buffers are black then.
        bool Update(const Platform::PadState pad)
        {
            ApplyHeldButtons(pad);
            SkipFileMode();

            const Gs::VideoModeId wanted = Storage::CurrentSettings().Video;
            if (wanted == _seen) return false;

            _seen = wanted;
            return Switch(wanted);
        }

    private:
        void ApplyHeldButtons(const Platform::PadState pad)
        {
            if (_isHeldRead || !Platform::IsPadReady()) return;

            _isHeldRead = true;

            Gs::VideoModeId id = Gs::VideoModeId::HD_1080I;
            if (!Gs::ModeOfHeldButtons(pad, Gs::IsPalConsole(), id)) return;

            Storage::Settings settings = Storage::CurrentSettings();

            settings.Video = id;
            Storage::ChangeSettings(settings);
            _isArgument = false;
            Core::Log("Launcher: Video mode %s from the held button", Gs::ModeOf(id).Name.data());
        }

        void SkipFileMode()
        {
            if (_isFileRead || !Storage::AreSettingsLoaded()) return;

            _isFileRead = true;
            if (_isArgument) _seen = Storage::CurrentSettings().Video;
        }

        bool Switch(const Gs::VideoModeId id)
        {
            if (id == _applied) return false;

            _applied = id;
            Gs::SwitchDisplay(*drawList, id);
            Core::Log("Launcher: Video mode %s", Gs::ModeOf(id).Name.data());
            return true;
        }

        Gs::VideoModeId _applied;
        Gs::VideoModeId _seen;
        bool _isArgument;
        bool _isHeldRead = false;
        bool _isFileRead = false;
    };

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
    const Gs::VideoModeId startMode = StartModeOf(argc, argv);
    StartVideo(startMode);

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
    VideoFollower video(startMode, IsModeArgument(argc, argv));

    for (;;)
    {
        const Platform::PadState pad = Platform::ReadPad();
        Ui::UpdateShell(shell, pad);
        if (!shell.Launch.IsEmpty()) LaunchChosenProgram(shell, dirty);

        if (video.Update(pad))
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

        if (isDrawn && !isWorkerStarted)
        {
            Storage::StartWorker();
            isWorkerStarted = true;
        }

        MarkBootProgress(program, isWorkerStarted);
    }
}
