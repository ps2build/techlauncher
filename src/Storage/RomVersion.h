#pragma once

namespace Storage
{
    // The worker thread calls this function one time at start. It reads "rom0:ROMVER" and publishes the region. It does not need the device modules. It does nothing if the
    // region is published already.
    void ReadRomRegion();
}
