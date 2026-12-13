#pragma once

#include "Core/Types.h"
#include "Storage/Directory.h"

namespace Ui
{
    // The marked rows of a list, by row index. A row index that is not valid is not marked.
    struct MarkSet
    {
        static constexpr usize WORD_COUNT = Storage::MAX_ENTRIES / 32;

        u32 Words[WORD_COUNT] = {};
        i32 Count = 0;
    };

    // Marks the row if it is not marked, and removes the mark if it is.
    void ToggleMark(MarkSet& marks, i32 index);

    [[nodiscard]] bool IsMarked(const MarkSet& marks, i32 index);

    void ClearMarks(MarkSet& marks);
}
