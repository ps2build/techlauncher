#include "Ui/LaunchNotice.h"

#include "Motion/Tokens.h"
#include "Ui/Layout.h"
#include "Ui/LaunchText.h"
#include "Ui/Palette.h"
#include "Ui/Widgets.h"

#include <algorithm>

namespace Ui
{
    namespace
    {
        constexpr i32 NOTICE_MAX_WIDTH = 380;
    }

    void ShowLaunchNotice(LaunchNotice& notice, const std::string_view path)
    {
        notice.Text = MissingText(path);
        Motion::Begin(notice.Shown, Motion::Token::NOTICE_HOLD);
    }

    bool IsLaunchNoticeShown(const LaunchNotice& notice)
    {
        return Motion::IsRunning(notice.Shown);
    }

    void DrawLaunchNotice(Gs::DrawList& list, const LaunchNotice& notice, const Fonts& fonts)
    {
        if (!IsLaunchNoticeShown(notice)) return;

        const std::string_view text = notice.Text.View();
        const i32 width = std::min(Gs::MeasureText(*fonts.Detail.Data, text), NOTICE_MAX_WIDTH);

        DrawTextFitted(list, fonts.Detail, Layout::SAFE_RIGHT - width, Layout::STRIP_CENTRE, width, text, Palette::TEXT);
    }
}
