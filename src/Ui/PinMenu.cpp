#include "Ui/PinMenu.h"

namespace Ui
{
    namespace
    {
        constexpr MenuRow PIN_ROW = {MenuAction::PIN_TO_HOME, "Pin to Home"};
        constexpr MenuRow UNPIN_ROW = {MenuAction::UNPIN_FROM_HOME, "Unpin from Home"};
    }

    bool FindPinRow(const Storage::Pin& pin, MenuRow& row)
    {
        if (Storage::IsPinned(pin.File.View()))
        {
            row = UNPIN_ROW;
            return true;
        }

        if (Storage::PinCount() >= Storage::MAX_PINS) return false;

        row = PIN_ROW;
        return true;
    }

    void OpenPinMenu(OptionsMenu& menu, const Storage::Pin& pin)
    {
        if (Storage::IsPinned(pin.File.View()))
        {
            OpenMenu(menu, std::span(&UNPIN_ROW, 1));
            return;
        }

        if (Storage::PinCount() < Storage::MAX_PINS) OpenMenu(menu, std::span(&PIN_ROW, 1));
    }

    void RunPinAction(const MenuAction action, const Storage::Pin& pin)
    {
        if (action == MenuAction::PIN_TO_HOME) Storage::AddPin(pin);
        if (action == MenuAction::UNPIN_FROM_HOME) Storage::RemovePin(pin.File.View());
    }
}
