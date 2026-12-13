#pragma once

#include <string_view>

namespace Storage
{
    // True if the name ends with ".elf". The case of a letter makes no difference.
    [[nodiscard]] bool IsProgram(std::string_view name);

    // The name without the ".elf" ending. Returns the whole name if it has no such ending.
    [[nodiscard]] std::string_view WithoutProgramEnding(std::string_view name);

    // Alphabetical order. The case of a letter makes no difference. Returns a negative value if `left` comes first.
    [[nodiscard]] int CompareNames(std::string_view left, std::string_view right);
}
