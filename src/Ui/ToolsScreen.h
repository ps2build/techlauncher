#pragma once

#include "Gs/DrawList.h"
#include "Platform/Pad.h"
#include "Storage/Path.h"
#include "Ui/ButtonStrip.h"
#include "Ui/ConfirmDialog.h"
#include "Ui/FilesScreen.h"
#include "Ui/Fonts.h"
#include "Ui/HexView.h"

namespace Ui
{
    struct ToolsState
    {
        // The current row of the tool list.
        i32 Current = 0;

        HexViewState Hex;

        // The file that the hex viewer opens: the focused file of Files. Empty if Files has none.
        Storage::Path HexCandidate;

        // True while the power off question is open. `AnswerToolsConfirm` clears it.
        bool IsAskingPowerOff = false;
    };

    // Up, Down, L2 and R2 move in the tool list. Cross starts the current tool. `confirm` takes the power off question.
    void UpdateTools(ToolsState& state, Platform::PadState pad, const FilesState& files, ConfirmDialog& confirm);

    // Does the power off if the question was the question of the tools and the user accepted. Call it with the choice
    // that `UpdateConfirm` returned. Returns true if the question was the question of the tools.
    bool AnswerToolsConfirm(ToolsState& state, ConfirmChoice choice);

    void DrawTools(Gs::DrawList& list, const ToolsState& state, const Fonts& fonts);

    [[nodiscard]] Strip ToolsStrip(const ToolsState& state);
} // namespace Ui
