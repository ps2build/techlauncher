#pragma once

#include "Gs/VideoMode.h"
#include "Platform/Pad.h"

#include <string_view>

namespace Gs
{
    // The launch argument of the program. Returns false if `argument` is not a mode name.
    [[nodiscard]] bool ModeOfArgument(std::string_view argument, VideoModeId& id);

    // The mode that a held button chooses. Triangle chooses 480p. Square chooses 576i on a PAL console and 480i on
    // another console. Returns false if neither button is held.
    [[nodiscard]] bool ModeOfHeldButtons(Platform::PadState pad, bool isPalConsole, VideoModeId& id);
}
