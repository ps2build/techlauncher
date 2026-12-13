#pragma once

#include "Gs/DrawList.h"
#include "Gs/VideoMode.h"
#include "Platform/Pad.h"
#include "Ui/ButtonStrip.h"
#include "Ui/ConfirmDialog.h"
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

        // True while the video mode question is open. `PreviousVideo` is the mode that a decline restores.
        bool IsAskingVideo = false;
        Gs::VideoModeId PreviousVideo = Gs::VideoModeId::HD_1080I;
    };

    // Right and Cross move the focus from the rail to the rows. Circle moves it back. In the rows, Up and Down move,
    // Left and Right change the value and Triangle sets the default value, in the rows that have a value to change. Cross
    // on the power off row opens the power off question in `confirm`. A new video mode applies at once and opens a
    // question that declines by itself after 15 seconds.
    void UpdateSettingsScreen(SettingsState& state, Platform::PadState pad, ConfirmDialog& confirm);

    // Does the power off if the question was the question of Settings and the user accepted. A decline of the video mode
    // question sets the previous mode again. Call it with the choice that
    // `UpdateConfirm` returned. Returns true if the question was the question of Settings.
    bool AnswerSettingsConfirm(SettingsState& state, ConfirmChoice choice);

    void DrawSettingsScreen(Gs::DrawList& list, const SettingsState& state, const Fonts& fonts);

    [[nodiscard]] Strip SettingsStrip(const SettingsState& state);
}
