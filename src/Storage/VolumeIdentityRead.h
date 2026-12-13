#pragma once

#include "Storage/Device.h"
#include "Storage/VolumeIdentity.h"

namespace Storage
{
    // The worker thread calls this function. It reads the identity of the volume in a ready device. A memory card gets
    // its port and the root fingerprint. A USB drive gets the root fingerprint. Returns false if the root does not
    // open.
    // TODO: Read the volume serial number and the sector count of a FAT volume from the boot sector. The EE has no
    // access to the block device here.
    [[nodiscard]] bool ReadVolumeIdentity(DeviceId device, VolumeIdentity& identity);
}
