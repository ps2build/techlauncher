#include "Ui/ButtonMap.h"

#include "Storage/Settings.h"

namespace Ui
{
    namespace
    {
        Platform::Button confirm = Platform::Button::CROSS;
    }

    void ApplyButtonMap()
    {
        const Platform::Button wanted =
            ConfirmButtonOf(Storage::PublishedRomRegion(), Storage::CurrentSettings().Confirm);

        if (wanted == confirm) return;

        confirm = wanted;
        Platform::SetConfirmButton(wanted);
    }

    Platform::Button ConfirmButton()
    {
        return confirm;
    }
}
