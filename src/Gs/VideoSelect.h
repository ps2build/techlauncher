#pragma once

#include "Gs/VideoMode.h"
#include "Platform/Pad.h"

#include <string_view>

namespace Gs
{
    // The launch arguments of the program, in any position after the program name: a mode name and "keep-iop".
    struct BootOptions
    {
        // True if an argument names a mode. `Mode` is the last mode name.
        bool HasMode = false;
        VideoModeId Mode = DEFAULT_VIDEO_MODE;

        // The IOP reset does not run, and the storage worker does not start. A network loader stays on the IOP.
        bool KeepIop = false;

        // The storage worker starts also when the IOP is kept.
        bool RunsStorage = false;
    };

    [[nodiscard]] BootOptions ParseBootArguments(int argc, const char* const* argv);

    // True if `argument` is the name of a mode.
    [[nodiscard]] bool ModeOfArgument(std::string_view argument, VideoModeId& id);

    // The mode that the buttons in `held` choose. Triangle chooses 480i. Square chooses 576i on a PAL console and 480i
    // on another console. Returns false if neither button is held.
    [[nodiscard]] bool ModeOfHeldButtons(u16 held, bool isPalConsole, VideoModeId& id);

    // The region of the console. PENDING until the worker has read it.
    enum class ConsoleRegion : u8
    {
        PENDING,
        NTSC,
        PAL,
    };

    // Takes the buttons that the user holds when the program starts. The pad can answer with empty buttons in its
    // first frames, thus the selector collects the buttons of the first frames after the pad is ready.
    class HeldModeSelector
    {
      public:
        // The number of frames after the pad is ready, in which a held button counts.
        static constexpr u32 COLLECT_FRAMES = 10;

        // Call it one time for each frame. Returns true one time, with the mode in `id`, when the buttons choose a mode.
        // Square waits until `region` is not PENDING.
        [[nodiscard]] bool Update(const Platform::PadState& pad, ConsoleRegion region, VideoModeId& id);

      private:
        u16 _held = 0;
        u32 _frames = 0;
        bool _isDone = false;
    };
}
