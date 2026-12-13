#pragma once

#include "Core/Types.h"

namespace Storage
{
    inline constexpr u32 HEX_ROW_BYTES = 16;

    // The most bytes that one read returns.
    inline constexpr u32 HEX_WINDOW_BYTES = 512;

    // The greatest offset of the top row, in bytes. It is a multiple of `HEX_ROW_BYTES`. The last row is the bottom row
    // of the view, or the offset is 0 if the file fits in `visibleRows` rows.
    [[nodiscard]] u32 HexMaxTop(u32 fileSize, u32 visibleRows);

    // The offset of the top row after a move of `rows` rows. A negative value moves up. The result stays in the file.
    [[nodiscard]] u32 HexMovedTop(u32 top, i32 rows, u32 fileSize, u32 visibleRows);

    // True if the bytes of `visibleRows` rows from `top` are inside the window that starts at `windowOffset`.
    [[nodiscard]] bool HexWindowCovers(u32 windowOffset, u32 windowLength, u32 top, u32 visibleRows, u32 fileSize);
} // namespace Storage
