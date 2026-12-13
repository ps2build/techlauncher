#pragma once

#include "Core/FixedString.h"
#include "Gs/DrawList.h"
#include "Ui/Fonts.h"

#include <string_view>

namespace Ui
{
    // A one-line notice at the right end of the button strip. It says which program did not open and on which device.
    struct LaunchNotice
    {
        Core::FixedString<96> Text;
        i32 FramesLeft = 0;
    };

    // Shows the notice "<title> is missing from <device>" for the program at `path`.
    void ShowLaunchNotice(LaunchNotice& notice, std::string_view path);

    // Call this function one time for each frame.
    void AdvanceLaunchNotice(LaunchNotice& notice);

    [[nodiscard]] bool IsLaunchNoticeShown(const LaunchNotice& notice);

    void DrawLaunchNotice(Gs::DrawList& list, const LaunchNotice& notice, const Fonts& fonts);
}
