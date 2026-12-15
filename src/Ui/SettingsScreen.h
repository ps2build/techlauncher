#pragma once

#include "Gs/DrawList.h"
#include "Gs/VideoMode.h"
#include "Motion/Timeline.h"
#include "Motion/Tween.h"
#include "Platform/Pad.h"
#include "Storage/PicturePosition.h"
#include "Ui/ButtonStrip.h"
#include "Ui/ConfirmDialog.h"
#include "Ui/FocusGlide.h"
#include "Ui/Fonts.h"
#include "Ui/PendingValue.h"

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

        // The mode that the video row shows before the user applies it. The row shows the active mode if the value is
        // not pending.
        PendingValue<Gs::VideoModeId> Video;

        // True while the video mode question is open. `PreviousVideo` is the mode that was on screen before, and a decline
        // restores it. `TrialVideo` is the mode on screen, and keeping it stores it.
        bool IsAskingVideo = false;
        Gs::VideoModeId PreviousVideo = Gs::DEFAULT_VIDEO_MODE;
        Gs::VideoModeId TrialVideo = Gs::DEFAULT_VIDEO_MODE;

        // The axis of the picture position that Left and Right change. Cross switches it. It is X while the row has no
        // focus.
        Storage::PositionAxis Axis = Storage::PositionAxis::X;

        // True while `Position` is on screen and not stored. The config file gets it when the focus leaves the row.
        bool IsPositionPending = false;
        Storage::PicturePosition Position;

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

    // Stores the picture position that is not stored yet, and discards the video mode that is not applied. Call it
    // when the screen is not shown any more.
    void LeaveSettingsScreen(SettingsState& state);

    // Right and Cross move the focus from the rail to the rows. Circle moves it back. In the rows, Up and Down move,
    // Left and Right change the value and Triangle sets the default value, in the rows that have a value to change. Cross
    // on the picture position row switches the axis. Cross on the power off row opens the power off question in
    // `confirm`. Left, Right and Triangle on the video row change only the mode that the row shows. Cross on the
    // video row puts that mode on screen and opens a question that declines by itself after 15 seconds. The config
    // file gets the mode only if the user keeps it. The row shows the mode on screen again if the focus leaves the
    // row. The picture position goes on screen at once and the config file gets it when the focus leaves the row.
    void UpdateSettingsScreen(SettingsState& state, Platform::PadState pad, ConfirmDialog& confirm);

    // Does the power off if the question was the question of Settings and the user accepted. A decline of the video mode
    // question puts the mode that was on screen before back, and keeps the stored mode. Keeping stores the mode. Call it with the choice that
    // `UpdateConfirm` returned. Returns true if the question was the question of Settings.
    bool AnswerSettingsConfirm(SettingsState& state, ConfirmChoice choice);

    void DrawSettingsScreen(Gs::DrawList& list, const SettingsState& state, const Fonts& fonts);

    [[nodiscard]] Strip SettingsStrip(const SettingsState& state);
}
