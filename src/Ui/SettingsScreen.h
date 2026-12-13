#pragma once

#include "Gs/DrawList.h"
#include "Platform/Pad.h"
#include "Ui/ButtonStrip.h"
#include "Ui/ConfirmDialog.h"
#include "Motion/Timeline.h"
#include "Motion/Tween.h"
#include "Ui/FocusGlide.h"
#include "Ui/Fonts.h"

namespace Ui
{
    struct SettingsState
    {
        // The open group of the rail, and the current row of that group.
        i32 Group = 0;
        i32 Row = 0;

        // True if the rows have the focus. If not, the rail has it.
        bool IsInRows = false;

        // True while the power off question is open. `AnswerSettingsConfirm` clears it.
        bool IsAskingPowerOff = false;

        // The panes of the current group and of the current row.
        FocusGlide RailPane;
        FocusGlide RowPane;

        // The value text of the current row comes in after a change: 1 hides it, 0 shows it. The arrow on the side of
        // the change moves out and back.
        Motion::Tween<1> ValueHidden;

        // The place of the ring of the chosen swatch, as a swatch index. The ring glides to a new swatch.
        Motion::Tween<1> RingIndex;
        Motion::Timeline Nudge;
        i32 NudgeSide = 0;
    };

    // Right and Cross move the focus from the rail to the rows. Circle moves it back. In the rows, Up and Down move,
    // Left and Right change the value and Triangle sets the default value, in the rows that have a value to change. Cross
    // on the power off row opens the power off question in `confirm`.
    void UpdateSettingsScreen(SettingsState& state, Platform::PadState pad, ConfirmDialog& confirm);

    // Does the power off if the question was the question of Settings and the user accepted. Call it with the choice that
    // `UpdateConfirm` returned. Returns true if the question was the question of Settings.
    bool AnswerSettingsConfirm(SettingsState& state, ConfirmChoice choice);

    void DrawSettingsScreen(Gs::DrawList& list, const SettingsState& state, const Fonts& fonts);

    [[nodiscard]] Strip SettingsStrip(const SettingsState& state);
}
