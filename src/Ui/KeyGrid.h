#pragma once

#include "Core/Types.h"

#include <string_view>

namespace Ui
{
    enum class KeyPage : u8
    {
        LOWER,
        UPPER,
        SYMBOLS,
    };

    inline constexpr i32 GRID_COLUMNS = 10;
    inline constexpr i32 GRID_ROWS = 4;

    // The row of the function keys, below the grid.
    inline constexpr i32 FUNCTION_ROW = GRID_ROWS;
    inline constexpr i32 FUNCTION_COUNT = 7;

    struct KeyFocus
    {
        i32 Row = 0;
        i32 Column = 0;
    };

    // The character of a place in the grid, or ' ' if the place has no key.
    [[nodiscard]] char KeyAt(KeyPage page, i32 row, i32 column);

    [[nodiscard]] i32 ColumnsOfRow(i32 row);

    // Moves the focus by one row and one column. The focus skips the places without a key and wraps around.
    [[nodiscard]] KeyFocus MoveKeyFocus(KeyPage page, KeyFocus focus, i32 stepRow, i32 stepColumn);

    // Moves the focus to the nearest place with a key. Call it after a change of the page.
    [[nodiscard]] KeyFocus SettleKeyFocus(KeyPage page, KeyFocus focus);
}
