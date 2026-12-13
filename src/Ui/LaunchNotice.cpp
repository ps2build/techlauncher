#include "Ui/LaunchNotice.h"

#include "Motion/Curve.h"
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

        float TotalSeconds()
        {
            return Motion::Token::NOTICE_IN.Seconds + Motion::Token::NOTICE_HOLD + Motion::Token::NOTICE_OUT.Seconds;
        }

        // 0 to 1 while the notice comes in, 1 while it stays, and 1 to 0 while it leaves.
        float OpacityOf(const LaunchNotice& notice)
        {
            const float seconds = Motion::SecondsOf(notice.Shown);
            const float inSeconds = Motion::Token::NOTICE_IN.Seconds;
            const float outStart = TotalSeconds() - Motion::Token::NOTICE_OUT.Seconds;

            if (seconds < inSeconds) return Motion::Ease(Motion::Token::NOTICE_IN.Ease, seconds / inSeconds);
            if (seconds < outStart) return 1.0f;

            const float leaving = (seconds - outStart) / Motion::Token::NOTICE_OUT.Seconds;

            return 1.0f - Motion::Ease(Motion::Token::NOTICE_OUT.Ease, std::min(leaving, 1.0f));
        }
    }

    void ShowLaunchNotice(LaunchNotice& notice, const std::string_view path)
    {
        notice.Text = MissingText(path);
        Motion::Begin(notice.Shown, TotalSeconds());
    }

    bool IsLaunchNoticeShown(const LaunchNotice& notice)
    {
        return Motion::IsRunning(notice.Shown);
    }

    void DrawLaunchNotice(Gs::DrawList& list, const LaunchNotice& notice, const Fonts& fonts)
    {
        if (!IsLaunchNoticeShown(notice)) return;

        const float opacity = OpacityOf(notice);
        const Gs::Color colour = Faded(Palette::TEXT, opacity);

        const std::string_view text = notice.Text.View();
        const i32 width = std::min(Gs::MeasureText(*fonts.Detail.Data, text), NOTICE_MAX_WIDTH);

        DrawTextFitted(list, fonts.Detail, Layout::SAFE_RIGHT - width, Layout::STRIP_CENTRE, width, text, colour);
    }
}
