#include "Ui/AppsMenu.h"

#include "Ui/PinMenu.h"

namespace Ui
{
    namespace
    {
        constexpr std::string_view FILTER_LABEL = "Devices";
    }

    void OpenAppsMenu(OptionsMenu& menu, const AppsState& state, const Storage::Pin& pin)
    {
        MenuRow rows[2];
        usize count = 0;

        rows[count++] = {MenuAction::VALUE_NEXT, FILTER_LABEL, FilterLabelOf(state)};

        MenuRow pinRow;
        if (!pin.File.IsEmpty() && FindPinRow(pin, pinRow)) rows[count++] = pinRow;

        OpenMenu(menu, std::span<const MenuRow>(rows, count));
    }

    void RunAppsAction(const MenuAction action, AppsState& state, OptionsMenu& menu)
    {
        if (action != MenuAction::VALUE_PREVIOUS && action != MenuAction::VALUE_NEXT) return;

        StepAppsFilter(state, action == MenuAction::VALUE_NEXT ? 1 : -1);
        menu.Rows[0].Value = FilterLabelOf(state);
    }
}
