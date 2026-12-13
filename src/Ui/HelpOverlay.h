#pragma once

#include "Gs/DrawList.h"
#include "Platform/Pad.h"
#include "Ui/ButtonStrip.h"
#include "Ui/Fonts.h"

namespace Ui
{
    // A panel of controls over the dimmed content area. The screen below keeps drawing but takes no input.
    struct HelpOverlay
    {
        bool IsOpen = false;
    };

    // SELECT opens the overlay. SELECT or Circle closes it. Returns the input that the screens get: none if the overlay
    // was open at the start of the frame or is open now.
    [[nodiscard]] Platform::PadState UpdateHelp(HelpOverlay& help, Platform::PadState pad);

    void DrawHelp(Gs::DrawList& list, const HelpOverlay& help, const Fonts& fonts);

    // The hints of the button strip while the overlay is open.
    [[nodiscard]] Strip HelpStrip();
}
