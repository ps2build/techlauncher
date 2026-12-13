#include "Ui/LaunchNotice.h"

#include "Storage/Path.h"
#include "Ui/Layout.h"
#include "Ui/Motion.h"
#include "Ui/Palette.h"
#include "Ui/Widgets.h"

namespace Ui
{
    namespace
    {
        constexpr float NOTICE_SECONDS = 4.0f;
        constexpr std::string_view MISSING_WORD = "Missing";

        // The name of a device that the monitor does not know, from the start of the path to the ':'.
        std::string_view PrefixOf(const std::string_view path)
        {
            return path.substr(0, path.find(':'));
        }
    }

    void ShowLaunchNotice(LaunchNotice& notice, const std::string_view path)
    {
        Storage::DeviceId device = Storage::DeviceId::MEMORY_CARD_1;

        notice.Text.Assign(Storage::FindDevice(path, device) ? std::string_view(Storage::Describe(device).Label)
                                                             : PrefixOf(path));
        notice.Text.Append("  ");
        notice.Text.Append(MISSING_WORD);
        notice.FramesLeft = FramesOf(NOTICE_SECONDS);
    }

    void AdvanceLaunchNotice(LaunchNotice& notice)
    {
        if (notice.FramesLeft > 0) notice.FramesLeft--;
    }

    bool IsLaunchNoticeShown(const LaunchNotice& notice)
    {
        return notice.FramesLeft > 0;
    }

    void DrawLaunchNotice(Gs::DrawList& list, const LaunchNotice& notice, const Fonts& fonts)
    {
        if (!IsLaunchNoticeShown(notice)) return;

        DrawTextRight(list, fonts.Detail, Layout::SAFE_RIGHT, Layout::STRIP_CENTRE, notice.Text.View(), Palette::TEXT);
    }
}
