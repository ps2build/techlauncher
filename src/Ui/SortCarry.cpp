#include "Ui/SortCarry.h"

namespace Ui
{
    namespace
    {
        bool IsRow(const std::span<const Storage::Entry> rows, const i32 index)
        {
            return index >= 0 && static_cast<usize>(index) < rows.size();
        }

        bool IsSaved(const SortCarry& carry, const u16 id)
        {
            return (carry.MarkWords[id / 32] & (1u << (id % 32))) != 0;
        }
    }

    void CaptureCarry(SortCarry& carry, const std::span<const Storage::Entry> rows, const i32 focus,
                      const MarkSet& marks)
    {
        carry = SortCarry();
        carry.IsValid = true;

        if (IsRow(rows, focus)) carry.FocusId = rows[static_cast<usize>(focus)].Id;

        for (usize i = 0; i < rows.size(); i++)
        {
            if (!IsMarked(marks, static_cast<i32>(i))) continue;

            const u16 id = rows[i].Id;
            carry.MarkWords[id / 32] |= 1u << (id % 32);
        }
    }

    void ApplyCarry(SortCarry& carry, const std::span<const Storage::Entry> rows, i32& focus, MarkSet& marks)
    {
        ClearMarks(marks);

        for (usize i = 0; i < rows.size(); i++)
        {
            if (rows[i].Id == carry.FocusId) focus = static_cast<i32>(i);
            if (IsSaved(carry, rows[i].Id)) ToggleMark(marks, static_cast<i32>(i));
        }

        carry.IsValid = false;
    }

    void BeginCarry(SortCarry& carry, const std::span<const Storage::Entry> rows, const i32 focus,
                    const MarkSet& marks, const bool isReady, const bool isUpdateWaiting)
    {
        if (isReady && isUpdateWaiting) CaptureCarry(carry, rows, focus, marks);
    }

    void FinishCarry(SortCarry& carry, const std::span<const Storage::Entry> rows, i32& focus, MarkSet& marks,
                     const bool isReady)
    {
        if (!isReady) carry.IsValid = false;
        if (!carry.IsValid) return;

        ApplyCarry(carry, rows, focus, marks);
    }
}
