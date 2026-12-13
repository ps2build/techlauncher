#include "Ui/MarkSet.h"

namespace Ui
{
    namespace
    {
        bool IsValid(const i32 index)
        {
            return index >= 0 && static_cast<usize>(index) < Storage::MAX_ENTRIES;
        }
    }

    void ToggleMark(MarkSet& marks, const i32 index)
    {
        if (!IsValid(index)) return;

        const u32 bit = 1u << (index % 32);
        u32& word = marks.Words[index / 32];

        marks.Count += (word & bit) != 0 ? -1 : 1;
        word ^= bit;
    }

    bool IsMarked(const MarkSet& marks, const i32 index)
    {
        if (!IsValid(index)) return false;

        return (marks.Words[index / 32] & (1u << (index % 32))) != 0;
    }

    void ClearMarks(MarkSet& marks)
    {
        if (marks.Count == 0) return;

        for (u32& word : marks.Words)
        {
            word = 0;
        }

        marks.Count = 0;
    }
}
