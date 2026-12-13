#pragma once

#include "Storage/FileDate.h"

namespace Storage
{
    // Reads the time of the last change of a path on the device "host:". The C library gives a wrong time for these
    // paths, thus this function reads the stat of the IOP. Returns false if the device gave no valid date.
    [[nodiscard]] bool ReadHostStamp(const char* path, Stamp& stamp);
}
