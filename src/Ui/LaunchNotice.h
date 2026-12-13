#pragma once

#include "Core/FixedString.h"
#include "Gs/DrawList.h"
#include "Ui/Fonts.h"

#include <string_view>

namespace Ui
{
    // A one-line notice at the right end of the button strip. It shows the device of a program that did not open.
    struct LaunchNotice
    {
        Core::FixedString<48> Text;
        i32 FramesLeft = 0;
    };

    // Shows the notice for the program at `path`. The text is the label of its device and the word "Missing".
    void ShowLaunchNotice(LaunchNotice& notice, std::string_view path);

    // Call this function one time for each frame.
    void AdvanceLaunchNotice(LaunchNotice& notice);

    [[nodiscard]] bool IsLaunchNoticeShown(const LaunchNotice& notice);

    void DrawLaunchNotice(Gs::DrawList& list, const LaunchNotice& notice, const Fonts& fonts);
}
