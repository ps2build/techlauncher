#pragma once

#include "Core/Types.h"

namespace Storage
{
    // The size of the file in bytes. Returns 0 if the file does not exist or does not open. The worker thread calls
    // this function.
    [[nodiscard]] u32 SizeOfFile(const char* path);
}
