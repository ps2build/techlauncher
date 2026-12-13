#pragma once

#include "Platform/Pad.h"
#include "Storage/RomRegion.h"
#include "Storage/Settings.h"

#include <string_view>

// The one place that maps the confirm and back buttons. The screens read Cross as confirm and Circle as back, and
// the hints write "X" for confirm and "O" for back. `ReadPad` exchanges the two buttons if Circle confirms.
namespace Ui
{
    [[nodiscard]] constexpr Platform::Button ConfirmButtonOf(const Storage::RomRegion region,
                                                             const Storage::ConfirmMode mode)
    {
        const bool isCircleByRegion = region == Storage::RomRegion::JAPAN;
        const bool isSwapped = mode == Storage::ConfirmMode::SWAPPED;

        return isCircleByRegion != isSwapped ? Platform::Button::CIRCLE : Platform::Button::CROSS;
    }

    [[nodiscard]] constexpr std::string_view ButtonName(const Platform::Button button)
    {
        return button == Platform::Button::CIRCLE ? "Circle" : "Cross";
    }

    // Returns the symbol that shows the button for a hint symbol. "X" is the confirm button and "O" is the back
    // button. Other symbols stay as they are.
    [[nodiscard]] constexpr std::string_view HintSymbolOf(const std::string_view symbol,
                                                          const Platform::Button confirm)
    {
        if (confirm != Platform::Button::CIRCLE) return symbol;
        if (symbol == "X") return "O";

        return symbol == "O" ? "X" : symbol;
    }

    // Returns the name that shows the button for the name of a button of the screens, "Cross" or "Circle".
    [[nodiscard]] constexpr std::string_view ButtonNameOf(const std::string_view name, const Platform::Button confirm)
    {
        if (confirm != Platform::Button::CIRCLE) return name;
        if (name == "Cross") return "Circle";

        return name == "Circle" ? "Cross" : name;
    }

    // Makes the pad follow the region and the setting. Call it one time for each frame.
    void ApplyButtonMap();

    [[nodiscard]] Platform::Button ConfirmButton();
}
