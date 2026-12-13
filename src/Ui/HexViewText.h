#pragma once

#include "Core/FixedString.h"

#include <span>

namespace Ui
{
    inline constexpr usize HEX_GROUP_BYTES = 4;

    // The offset as 8 upper-case hex digits.
    [[nodiscard]] Core::FixedString<12> HexOffsetText(u32 offset);

    // The bytes as upper-case hex pairs with one space between them: "00 1F A0 FF".
    [[nodiscard]] Core::FixedString<16> HexGroupText(std::span<const u8> bytes);

    // The bytes as characters. A byte that is not a printable ASCII character is shown as '.'.
    [[nodiscard]] Core::FixedString<20> AsciiText(std::span<const u8> bytes);
} // namespace Ui
