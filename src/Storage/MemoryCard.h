#pragma once

#include "Core/Types.h"

namespace Storage
{
    struct CardInfo
    {
        // True if the card is a formatted PS2 card.
        bool IsFormatted = false;
        u32 FreeBytes = 0;
    };

    // The worker thread calls this function. It starts the memory card library.
    // Call it after the IOP has the memory card modules. Calling it again does nothing.
    void StartMemoryCards();

    // The worker thread calls this function. It waits for the memory card to answer.
    // Returns false if the library did not start or the card gave an access error.
    [[nodiscard]] bool ReadCardInfo(i32 port, CardInfo& info);
}
