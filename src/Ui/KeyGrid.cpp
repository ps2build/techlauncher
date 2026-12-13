#include "Ui/KeyGrid.h"

#include <algorithm>
#include <array>

namespace Ui
{
    namespace
    {
        using Rows = std::array<std::string_view, GRID_ROWS>;

        // A space in a table is a place without a key.
        constexpr Rows LOWER_KEYS = {"1234567890", "qwertyuiop", "asdfghjkl_", "zxcvbnm-.~"};
        constexpr Rows UPPER_KEYS = {"1234567890", "QWERTYUIOP", "ASDFGHJKL_", "ZXCVBNM-.~"};
        constexpr Rows SYMBOL_KEYS = {"!#$%&'()-@", "^_`{}~+,;=", "[].       ", "          "};

        const Rows& KeysOf(const KeyPage page)
        {
            if (page == KeyPage::UPPER) return UPPER_KEYS;

            return page == KeyPage::SYMBOLS ? SYMBOL_KEYS : LOWER_KEYS;
        }

        i32 Wrap(const i32 value, const i32 count)
        {
            return (value % count + count) % count;
        }

        bool HasKey(const KeyPage page, const i32 row, const i32 column)
        {
            return row == FUNCTION_ROW || KeyAt(page, row, column) != ' ';
        }

        bool RowHasKeys(const KeyPage page, const i32 row)
        {
            for (i32 column = 0; column < ColumnsOfRow(row); column++)
            {
                if (HasKey(page, row, column)) return true;
            }

            return false;
        }

        // The column of the row with a key that is nearest to `column`. The function row always has keys.
        i32 NearestColumn(const KeyPage page, const i32 row, const i32 column)
        {
            const i32 columns = ColumnsOfRow(row);
            const i32 start = std::clamp(column, 0, columns - 1);

            for (i32 distance = 0; distance < columns; distance++)
            {
                if (start - distance >= 0 && HasKey(page, row, start - distance)) return start - distance;
                if (start + distance < columns && HasKey(page, row, start + distance)) return start + distance;
            }

            return start;
        }

        i32 ColumnAfterRowChange(const i32 column, const i32 rowBefore, const i32 rowAfter)
        {
            if (rowAfter == FUNCTION_ROW && rowBefore != FUNCTION_ROW) return column * FUNCTION_COUNT / GRID_COLUMNS;
            if (rowBefore == FUNCTION_ROW && rowAfter != FUNCTION_ROW) return (column * GRID_COLUMNS + 5) / FUNCTION_COUNT;

            return column;
        }

        i32 NextRow(const KeyPage page, const i32 row, const i32 step)
        {
            const i32 rows = FUNCTION_ROW + 1;
            i32 next = row;

            for (i32 tries = 0; tries < rows; tries++)
            {
                next = Wrap(next + step, rows);
                if (RowHasKeys(page, next)) return next;
            }

            return row;
        }

        i32 NextColumn(const KeyPage page, const i32 row, const i32 column, const i32 step)
        {
            const i32 columns = ColumnsOfRow(row);
            i32 next = column;

            for (i32 tries = 0; tries < columns; tries++)
            {
                next = Wrap(next + step, columns);
                if (HasKey(page, row, next)) return next;
            }

            return column;
        }
    }

    char KeyAt(const KeyPage page, const i32 row, const i32 column)
    {
        return KeysOf(page)[static_cast<usize>(row)][static_cast<usize>(column)];
    }

    i32 ColumnsOfRow(const i32 row)
    {
        return row == FUNCTION_ROW ? FUNCTION_COUNT : GRID_COLUMNS;
    }

    KeyFocus SettleKeyFocus(const KeyPage page, const KeyFocus focus)
    {
        KeyFocus settled = focus;

        if (!RowHasKeys(page, settled.Row)) settled.Row = NextRow(page, settled.Row, 1);

        settled.Column = NearestColumn(page, settled.Row, settled.Column);
        return settled;
    }

    KeyFocus MoveKeyFocus(const KeyPage page, const KeyFocus focus, const i32 stepRow, const i32 stepColumn)
    {
        KeyFocus moved = focus;

        if (stepRow != 0)
        {
            moved.Row = NextRow(page, focus.Row, stepRow);
            moved.Column = ColumnAfterRowChange(focus.Column, focus.Row, moved.Row);
            moved.Column = NearestColumn(page, moved.Row, moved.Column);
        }

        if (stepColumn != 0) moved.Column = NextColumn(page, moved.Row, moved.Column, stepColumn);

        return moved;
    }
}
