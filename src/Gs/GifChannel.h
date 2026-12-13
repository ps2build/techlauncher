#pragma once

#include "Core/Types.h"

namespace Gs
{
    // Sends `qwordCount` qwords to the GS. `data` must have 16-byte alignment.
    // Blocks until the GS has accepted the previous transfer. Does not wait for this transfer.
    void SendToGif(const void* data, u32 qwordCount);

    // Blocks until the GIF channel has read its data. Returns after a limit if the channel does not end, see `Stall.h`.
    void WaitGifIdle();

    // Blocks until no path of the GIF is active and its FIFO is empty. The limit is the same as for `WaitGifIdle`.
    void WaitGifPathsIdle();

    // Stops the GIF channel and sets its address registers to 0.
    void ResetGifChannel();

    // Resets the GIF so that it takes new data on all paths. Call it one time before the first chain on PATH2.
    void ResetGif();
}
