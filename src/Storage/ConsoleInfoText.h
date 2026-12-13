#pragma once

#include "Core/FixedString.h"

#include <string_view>

namespace Storage
{
    enum class ConsoleInfoState : u8
    {
        PENDING,
        READY,
        FAILED,
    };

    struct ConsoleInfo
    {
        ConsoleInfoState State = ConsoleInfoState::PENDING;

        // The ROM version, like "2.50".
        Core::FixedString<8> Version;
        std::string_view Region;
        std::string_view Kind;

        // The build date of the ROM, like "2010-02-10".
        Core::FixedString<12> Date;

        // The text of rom0:ROMVER without the line end.
        Core::FixedString<24> Raw;
    };

    // Reads the text of rom0:ROMVER: 4 digits of version, a region letter, a type letter and 8 digits of date, like
    // "0250EC20100210". Returns false if the text has another form. `info` is then not changed.
    [[nodiscard]] bool ParseRomVersion(std::string_view text, ConsoleInfo& info);
} // namespace Storage
