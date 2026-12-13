#pragma once

#include "Core/FixedString.h"
#include "Storage/Pins.h"

#include <string_view>

// The text of the config file: one `key=value` per line. A pin is the line `pin=<full path>`. The pin lines are in
// the order of Home. Other lines are kept as they are.
namespace Storage
{
    inline constexpr usize MAX_CONFIG_BYTES = 8192;

    using ConfigText = Core::FixedString<MAX_CONFIG_BYTES + 1>;

    struct PinFiles
    {
        Path Files[MAX_PINS];
        usize Count = 0;
    };

    // Reads the pins of the text. A pin line that the list cannot take stays out of the list: a path that is not valid,
    // a file that is already in the list, or a pin after the last free place.
    void ParseConfigPins(std::string_view text, PinFiles& pins);

    // Builds the text for `pins` from the `original` text. Each pin line that `ParseConfigPins` takes shows the next
    // pin in its place. The pin lines that are left over are removed. The pins that are left over are added at the end.
    // A pin line for a file that is already in the list is removed. A pin line that the list cannot take stays as it
    // is, like all other lines, with its line end. Returns false if the text does not fit in `text`.
    [[nodiscard]] bool BuildConfigText(std::string_view original, const PinFiles& pins, ConfigText& text);
}
