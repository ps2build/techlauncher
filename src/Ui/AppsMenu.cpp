#include "Ui/AppsMenu.h"

#include "Ui/PinMenu.h"

#include <algorithm>

namespace Ui
{
    namespace
    {
        constexpr std::string_view FILTER_LABEL = "Devices";
        constexpr usize APPS_MENU_ROWS = 2;

        usize FillRows(MenuRow (&rows)[APPS_MENU_ROWS], const AppsState& state, const Storage::Pin& pin)
        {
            usize count = 0;

            rows[count++] = {MenuAction::VALUE_NEXT, FILTER_LABEL, FilterLabelOf(state)};

            MenuRow pinRow;
            if (!pin.File.IsEmpty() && FindPinRow(pin, pinRow)) rows[count++] = pinRow;

            return count;
        }
    }

    void OpenAppsMenu(OptionsMenu& menu, const AppsState& state, const Storage::Pin& pin)
    {
        MenuRow rows[APPS_MENU_ROWS];
        const usize count = FillRows(rows, state, pin);

        OpenMenu(menu, std::span<const MenuRow>(rows, count));
    }

    void RunAppsAction(const MenuAction action, AppsState& state, OptionsMenu& menu, Storage::Pin& menuPin)
    {
        if (action != MenuAction::VALUE_PREVIOUS && action != MenuAction::VALUE_NEXT) return;

        StepAppsFilter(state, action == MenuAction::VALUE_NEXT ? 1 : -1);
        menuPin = FocusedAppPin(state);

        MenuRow rows[APPS_MENU_ROWS];
        menu.Count = FillRows(rows, state, menuPin);
        std::copy(rows, rows + menu.Count, menu.Rows);
    }
}
