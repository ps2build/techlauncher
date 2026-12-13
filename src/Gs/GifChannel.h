#pragma once

#include "Core/Types.h"

namespace Gs
{
    // Sends `qwordCount` qwords to the GS. `data` must have 16-byte alignment.
    // Blocks until the GS has accepted the previous transfer. Does not wait for this transfer.
    void SendToGif(const void* data, u32 qwordCount);

    void WaitGifIdle();

    // Resets the GIF so that it takes new data on all paths. Call it one time before the first chain on PATH2.
    void ResetGif();
}
