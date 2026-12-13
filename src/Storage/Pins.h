#pragma once

#include "Core/FixedString.h"
#include "Storage/AppCatalogue.h"
#include "Storage/Device.h"
#include "Storage/Path.h"

#include <span>
#include <string_view>

namespace Storage
{
    inline constexpr usize MAX_PINS = 16;

    // A program that the user pinned to Home.
    struct Pin
    {
        Path File;

        // The file name without the ".elf" ending.
        Core::FixedString<64> Name;
        u32 Size = 0;
        DeviceId Device = DeviceId::MEMORY_CARD_1;

        // False if the file is on a device that `FindDevice` does not know. `Device` has no meaning then.
        bool HasDevice = true;
    };

    // The pins in the order that Home shows them. The frame thread uses these functions. The list is empty at start.
    // A file is the same pin in any letter case.

    // Adds `pin` after the last pin. Returns false if the list is full or if a pin with the same file is in the list.
    bool AddPin(const Pin& pin);

    // Removes the pin with this file. Returns false if there is no such pin.
    bool RemovePin(std::string_view file);

    // Removes each pin whose file is `folder` or is below it. Returns the number of pins that it removed.
    usize RemovePinsInside(std::string_view folder);

    // Moves the pin at `from` to `to`, and the pins between them by one place. Returns false if a place is not valid or
    // the places are the same.
    bool MovePin(usize from, usize to);

    // Replaces the list. A pin that repeats a file and a pin after the last free place are left out.
    void ReplacePins(std::span<const Pin> pins);

    [[nodiscard]] bool IsPinned(std::string_view file);

    [[nodiscard]] usize PinCount();

    // `index` must be less than `PinCount`.
    [[nodiscard]] const Pin& PinAt(usize index);

    // The version changes when a pin is added or removed or when the list is replaced with other pins. A change of the
    // size of a pin does not change it.
    [[nodiscard]] u32 PinVersion();

    // Copies the size of each pin that is also an app in `apps`. Call this if `apps` changed. It also does the work
    // after the pins changed.
    void UpdatePinDetails(const AppCatalogue& apps, bool isCatalogueNew);
}
