#include "Storage/FileName.h"

#include "Core/Types.h"

#include <algorithm>
#include <cctype>

namespace Storage
{
    namespace
    {
        constexpr std::string_view PROGRAM_ENDING = ".elf";
    }

    bool IsProgram(const std::string_view name)
    {
        if (name.size() < PROGRAM_ENDING.size()) return false;

        const std::string_view end = name.substr(name.size() - PROGRAM_ENDING.size());
        for (usize i = 0; i < PROGRAM_ENDING.size(); i++)
        {
            if (std::tolower(static_cast<u8>(end[i])) != PROGRAM_ENDING[i]) return false;
        }

        return true;
    }

    std::string_view WithoutProgramEnding(const std::string_view name)
    {
        if (!IsProgram(name)) return name;

        return name.substr(0, name.size() - PROGRAM_ENDING.size());
    }

    int CompareNames(const std::string_view left, const std::string_view right)
    {
        const usize count = std::min(left.size(), right.size());
        for (usize i = 0; i < count; i++)
        {
            const int difference = std::tolower(static_cast<u8>(left[i])) - std::tolower(static_cast<u8>(right[i]));
            if (difference != 0) return difference;
        }

        return static_cast<int>(left.size()) - static_cast<int>(right.size());
    }
}
