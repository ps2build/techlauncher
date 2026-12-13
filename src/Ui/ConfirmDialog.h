#pragma once

#include "Core/FixedString.h"
#include "Gs/DrawList.h"
#include "Platform/Pad.h"
#include "Ui/ButtonStrip.h"
#include "Ui/Fonts.h"

#include <span>
#include <string_view>

namespace Ui
{
    enum class ConfirmChoice : u8
    {
        NONE,

        // The user chose the first button.
        ACCEPT,

        // The user chose the second button, or pressed Circle.
        DECLINE,
    };

    // A question over the dimmed content area. The first button does the action, the second button keeps things as
    // they are and has the focus when the dialog opens.
    struct ConfirmDialog
    {
        bool IsOpen = false;
        Core::FixedString<48> Title;
        Core::FixedString<512> Text;
        Core::FixedString<24> AcceptLabel;
        Core::FixedString<24> DeclineLabel;

        // 0 is the first button.
        i32 Focus = 1;

        // The number of frames after which the dialog closes and returns `DECLINE`. The value 0 is no limit.
        i32 TimeoutFrames = 0;
    };

    void OpenConfirm(ConfirmDialog& dialog, std::string_view title, std::string_view text,
                     std::string_view acceptLabel, std::string_view declineLabel, i32 timeoutFrames = 0);

    // Left and Right move the focus. Cross chooses the button that has the focus. Circle declines. A dialog with
    // `TimeoutFrames` declines after that number of calls. The dialog closes when it returns a choice.
    [[nodiscard]] ConfirmChoice UpdateConfirm(ConfirmDialog& dialog, Platform::PadState pad);

    void DrawConfirm(Gs::DrawList& list, const ConfirmDialog& dialog, const Fonts& fonts);

    // The hints of the button strip while a dialog is open.
    [[nodiscard]] std::span<const Hint> ConfirmHints();
}
