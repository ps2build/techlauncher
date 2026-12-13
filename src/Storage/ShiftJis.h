#pragma once

#include "Core/Types.h"

#include <span>

namespace Storage
{
    inline constexpr u32 REPLACEMENT_CHARACTER = 0xFFFD;

    // Converts one Shift-JIS character to a Unicode code point. It reads 1 or 2 bytes from `bytes` and sets `used`.
    // It supports ASCII, half-width katakana and the JIS X 0208 rows 1 (punctuation), 3 (full-width ASCII), 4 (hiragana)
    // and 5 (katakana). Every other character gives `REPLACEMENT_CHARACTER`. `bytes` is not empty.
    [[nodiscard]] u32 DecodeShiftJis(std::span<const u8> bytes, usize& used);

    // Writes the UTF-8 form of `codePoint` to `out`, which holds at least 4 bytes. Returns the byte count.
    [[nodiscard]] usize EncodeUtf8(u32 codePoint, char* out);
}
