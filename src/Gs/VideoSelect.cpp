#include "Gs/VideoSelect.h"

namespace Gs
{
    bool ModeOfArgument(const std::string_view argument, VideoModeId& id)
    {
        return FindModeByName(argument, id);
    }

    bool ModeOfHeldButtons(const Platform::PadState pad, const bool isPalConsole, VideoModeId& id)
    {
        if (pad.IsHeld(Platform::Button::TRIANGLE))
        {
            id = VideoModeId::ED_480P;
            return true;
        }

        if (!pad.IsHeld(Platform::Button::SQUARE)) return false;

        id = isPalConsole ? VideoModeId::SD_576I : VideoModeId::SD_480I;
        return true;
    }
}
