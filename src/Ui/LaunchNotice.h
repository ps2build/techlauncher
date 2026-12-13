#pragma once

#include "Core/FixedString.h"
#include "Gs/DrawList.h"
#include "Motion/Timeline.h"
#include "Ui/Fonts.h"

#include <string_view>

namespace Ui
{
    // A one-line notice at the right end of the button strip. It says which program did not open and on which device.
    struct LaunchNotice
    {
        Core::FixedString<96> Text;
        Motion::Timeline Shown;
    };

    // Shows the notice "<title> is missing from <device>" for the program at `path`.
    void ShowLaunchNotice(LaunchNotice& notice, std::string_view path);

    [[nodiscard]] bool IsLaunchNoticeShown(const LaunchNotice& notice);

    // Wakes the frame gate when the notice starts to fade out. Call it one time for each loop.
    void UpdateLaunchNotice(const LaunchNotice& notice);

    void DrawLaunchNotice(Gs::DrawList& list, const LaunchNotice& notice, const Fonts& fonts);
}
