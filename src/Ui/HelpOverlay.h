#pragma once

#include "Gs/DrawList.h"
#include "Motion/Tween.h"
#include "Platform/Pad.h"
#include "Ui/ButtonStrip.h"
#include "Ui/Fonts.h"
#include "Ui/HelpRows.h"

namespace Ui
{
    // A panel of controls over the dimmed content area. The screen below keeps drawing but takes no input.
    struct HelpOverlay
    {
        bool IsOpen = false;

        Motion::Tween<1> Rise;
    };

    // SELECT opens the overlay. SELECT or Circle closes it. Returns the input that the screens get: none if the overlay
    // was open at the start of the frame or is open now.
    [[nodiscard]] Platform::PadState UpdateHelp(HelpOverlay& help, Platform::PadState pad);

    // The panel lists the controls of the screen `page` and the controls of all screens.
    void DrawHelp(Gs::DrawList& list, const HelpOverlay& help, HelpPage page, const Fonts& fonts);

    // The hints of the button strip while the overlay is open.
    [[nodiscard]] Strip HelpStrip();
}
