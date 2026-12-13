#include "Storage/HexWindow.h"

#include <algorithm>

namespace Storage
{
    u32 HexMaxTop(const u32 fileSize, const u32 visibleRows)
    {
        const u64 rows = (static_cast<u64>(fileSize) + HEX_ROW_BYTES - 1) / HEX_ROW_BYTES;
        if (rows <= visibleRows) return 0;

        return static_cast<u32>((rows - visibleRows) * HEX_ROW_BYTES);
    }

    u32 HexMovedTop(const u32 top, const i32 rows, const u32 fileSize, const u32 visibleRows)
    {
        const i64 moved = static_cast<i64>(top) + static_cast<i64>(rows) * HEX_ROW_BYTES;
        const i64 last = HexMaxTop(fileSize, visibleRows);

        return static_cast<u32>(std::clamp<i64>(moved, 0, last));
    }

    bool HexWindowCovers(const u32 windowOffset, const u32 windowLength, const u32 top, const u32 visibleRows,
                         const u32 fileSize)
    {
        const u64 wanted = static_cast<u64>(top) + static_cast<u64>(visibleRows) * HEX_ROW_BYTES;
        const u64 end = std::min<u64>(wanted, fileSize);

        return top >= windowOffset && end <= static_cast<u64>(windowOffset) + windowLength;
    }
} // namespace Storage
