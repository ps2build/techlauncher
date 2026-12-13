#pragma once

#include "Core/FixedString.h"

#include <string_view>

namespace Ui
{
    // The text "<title> is missing from <device>" for the program at `path`. The title is the file name without ".elf",
    // or the name of the folder if the file is "BOOT".
    [[nodiscard]] Core::FixedString<96> MissingText(std::string_view path);
}
