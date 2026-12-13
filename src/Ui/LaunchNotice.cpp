#include "Ui/LaunchNotice.h"

#include "Ui/Layout.h"
#include "Ui/LaunchText.h"
#include "Ui/Motion.h"
#include "Ui/Palette.h"
#include "Ui/Widgets.h"

#include <algorithm>

namespace Ui
{
    namespace
    {
        constexpr float NOTICE_SECONDS = 4.0f;
        constexpr i32 NOTICE_MAX_WIDTH = 380;
    }

    void ShowLaunchNotice(LaunchNotice& notice, const std::string_view path)
    {
        notice.Text = MissingText(path);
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

        const std::string_view text = notice.Text.View();
        const i32 width = std::min(Gs::MeasureText(*fonts.Detail.Data, text), NOTICE_MAX_WIDTH);

        DrawTextFitted(list, fonts.Detail, Layout::SAFE_RIGHT - width, Layout::STRIP_CENTRE, width, text, Palette::TEXT);
    }
}
