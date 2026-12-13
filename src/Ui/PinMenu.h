#pragma once

#include "Storage/Pins.h"
#include "Ui/OptionsMenu.h"

namespace Ui
{
    // Opens `menu` with the pin actions that work for `pin`. Does nothing if there are none: the pin list is full and
    // `pin` is not in it.
    void OpenPinMenu(OptionsMenu& menu, const Storage::Pin& pin);

    // Sets `row` to the pin action that works for `pin`. Returns false if there is none: the pin list is full and `pin`
    // is not in it.
    [[nodiscard]] bool FindPinRow(const Storage::Pin& pin, MenuRow& row);

    // Does the action that the menu returned for `pin`.
    void RunPinAction(MenuAction action, const Storage::Pin& pin);
}
