#pragma once

#include "Core/FixedString.h"

#include <string_view>

namespace Launch
{
    enum class DiscBootKind : u8
    {
        NONE,
        PS2,
        PS1,
    };

    // The program that a disc starts, for example "cdrom0:\SLUS_200.62;1".
    struct DiscBoot
    {
        DiscBootKind Kind = DiscBootKind::NONE;
        Core::FixedString<128> Program;
    };

    // Reads the text of SYSTEM.CNF. A `BOOT2` line gives a PS2 disc, else a `BOOT` line gives a PS1 disc. The key is
    // not case sensitive and spaces around the key and the value are ignored. The kind is `NONE` if no line gives a
    // value that fits.
    [[nodiscard]] DiscBoot ParseSystemCnf(std::string_view text);
}
