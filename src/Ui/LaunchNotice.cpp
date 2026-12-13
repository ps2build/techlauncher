#include "Ui/LaunchNotice.h"

#include "Motion/Tokens.h"
#include "Ui/LaunchText.h"
#include "Ui/Layout.h"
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
        Motion::BeginEnvelope(notice.Shown, Motion::Token::NOTICE_IN, Motion::Token::NOTICE_HOLD,
                              Motion::Token::NOTICE_OUT);
    }

    bool IsLaunchNoticeShown(const LaunchNotice& notice)
    {
        return Motion::IsOpen(notice.Shown);
    }

    void UpdateLaunchNotice(const LaunchNotice& notice)
    {
        (void)Motion::EnvelopeOf(notice.Shown, Motion::Token::NOTICE_IN, Motion::Token::NOTICE_HOLD,
                                 Motion::Token::NOTICE_OUT);
    }

    void DrawLaunchNotice(Gs::DrawList& list, const LaunchNotice& notice, const Fonts& fonts)
    {
        if (!IsLaunchNoticeShown(notice)) return;

        const float opacity = Motion::EnvelopeOf(notice.Shown, Motion::Token::NOTICE_IN, Motion::Token::NOTICE_HOLD,
                                                 Motion::Token::NOTICE_OUT);
        const Gs::Color colour = Faded(Palette::TEXT, opacity);

        const std::string_view text = notice.Text.View();
        const i32 width = std::min(Gs::MeasureText(*fonts.Detail.Data, text), NOTICE_MAX_WIDTH);

        DrawTextFitted(list, fonts.Detail, Layout::SAFE_RIGHT - width, Layout::STRIP_CENTRE, width, text, colour);
    }
}
