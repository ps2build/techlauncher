#pragma once

#include "Storage/Pins.h"

namespace Ui
{
    // Home shows the disc first while a disc is ready, then the pins.
    inline constexpr usize MAX_HOME_ENTRIES = Storage::MAX_PINS + 1;

    // Reads if the disc is ready. Call it one time at the start of each Home frame, so that all of the frame sees the
    // same entries.
    void SyncHomeEntries();

    [[nodiscard]] bool HasDiscEntry();

    [[nodiscard]] usize HomeEntryCount();

    // The index of the first pin: 1 while the disc entry shows, else 0.
    [[nodiscard]] usize FirstPinEntry();

    // `index` must be less than `HomeEntryCount`.
    [[nodiscard]] const Storage::Pin& HomeEntryAt(usize index);

    [[nodiscard]] bool IsDiscEntry(const Storage::Pin& entry);
}
