#include "Gs/VideoSelect.h"

namespace Gs
{
    namespace
    {
        constexpr std::string_view KEEP_IOP = "keep-iop";
        constexpr std::string_view RUN_STORAGE = "storage";
    }

    BootOptions ParseBootArguments(const int argc, const char* const* const argv)
    {
        BootOptions options;

        for (int i = 1; i < argc; i++)
        {
            const std::string_view argument = argv[i] == nullptr ? std::string_view() : argv[i];

            if (argument == KEEP_IOP)
            {
                options.KeepIop = true;
                continue;
            }

            if (argument == RUN_STORAGE)
            {
                options.RunsStorage = true;
                continue;
            }

            VideoModeId id = DEFAULT_VIDEO_MODE;
            if (!ModeOfArgument(argument, id)) continue;

            options.HasMode = true;
            options.Mode = id;
        }

        return options;
    }

    bool ModeOfArgument(const std::string_view argument, VideoModeId& id)
    {
        return FindModeByName(argument, id);
    }

    bool ModeOfHeldButtons(const u16 held, const bool isPalConsole, VideoModeId& id)
    {
        if ((held & static_cast<u16>(Platform::Button::TRIANGLE)) != 0)
        {
            id = VideoModeId::SD_480I;
            return true;
        }

        if ((held & static_cast<u16>(Platform::Button::SQUARE)) == 0) return false;

        id = isPalConsole ? VideoModeId::SD_576I : VideoModeId::SD_480I;
        return true;
    }

    bool HeldModeSelector::Update(const Platform::PadState& pad, const ConsoleRegion region, VideoModeId& id)
    {
        if (_isDone || !pad.IsReady) return false;

        if (_frames < COLLECT_FRAMES)
        {
            _held = static_cast<u16>(_held | pad.Held);
            _frames++;
            return false;
        }

        const bool isSquareOnly = (_held & static_cast<u16>(Platform::Button::TRIANGLE)) == 0;
        if (isSquareOnly && (_held & static_cast<u16>(Platform::Button::SQUARE)) != 0 && region == ConsoleRegion::PENDING)
        {
            return false;
        }

        _isDone = true;
        return ModeOfHeldButtons(_held, region == ConsoleRegion::PAL, id);
    }
}
