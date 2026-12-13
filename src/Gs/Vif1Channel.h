#pragma once

#include "Core/Types.h"

namespace Gs
{
    // Sets the DMA controller, the VIF1 and the GIF to the state that the SDK sets before it uses the GS. The first
    // chain on PATH2 does not end if the GIF has an old state. Call it one time before the first chain.
    void StartVif1();

    // Starts the DMA channel of the VIF1 in chain mode. `chain` is the first DMA tag and has 16-byte alignment. The
    // caller writes the data cache back before the call. Does not wait for the transfer. The previous chain must
    // have ended: call `WaitVif1DmaIdle` first.
    void SendVif1Chain(const void* chain);

    // Blocks until the DMA channel has read the whole chain. After that the memory of the chain is free. If the channel
    // does not end in 2 s, the function logs the registers, shows a magenta screen and returns (see `Stall.h`).
    void WaitVif1DmaIdle();

    // Blocks until the VIF1 and the GIF have finished all the work that was sent. The GS can still draw.
    void WaitFrameIdle();
}
