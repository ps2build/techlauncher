#pragma once

#include "Storage/Pins.h"
#include "Ui/AppsScreen.h"
#include "Ui/OptionsMenu.h"

namespace Ui
{
    // Opens the options of Apps. The first row is the device filter. The pin action follows if `pin` is an app and the
    // pin action works for it.
    void OpenAppsMenu(OptionsMenu& menu, const AppsState& state, const Storage::Pin& pin);

    // Steps the device filter if the menu returned a step of the filter row, and shows the new value in the row. Then
    // the pin action of the menu is for the app that the grid focuses, and `menuPin` is that app.
    void RunAppsAction(MenuAction action, AppsState& state, OptionsMenu& menu, Storage::Pin& menuPin);
}
