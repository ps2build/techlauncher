#pragma once

#include "Core/FixedString.h"

namespace Core
{
    // A file size as text: "512 B", "96 KB" or "1.4 MB". A unit is 1024 of the unit below it.
    [[nodiscard]] FixedString<16> FormatByteSize(u32 bytes);
}
