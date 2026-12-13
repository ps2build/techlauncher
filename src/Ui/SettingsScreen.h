#pragma once

#include "Gs/DrawList.h"
#include "Platform/Pad.h"
#include "Ui/ButtonStrip.h"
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
    };

    // Right and Cross move the focus from the rail to the rows. Circle moves it back. In the rows, Up and Down move,
    // Left and Right change the value and Triangle sets the default value.
    void UpdateSettingsScreen(SettingsState& state, Platform::PadState pad);

    void DrawSettingsScreen(Gs::DrawList& list, const SettingsState& state, const Fonts& fonts);

    [[nodiscard]] Strip SettingsStrip(const SettingsState& state);
}
