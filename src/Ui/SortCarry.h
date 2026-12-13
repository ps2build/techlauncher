#pragma once

#include "Core/Types.h"
#include "Storage/Directory.h"
#include "Ui/MarkSet.h"

#include <span>

namespace Ui
{
    // The focus and the marks of a listing, by `Storage::Entry::Id`. It keeps them while the worker sorts the listing
    // again, because the rows change places.
    struct SortCarry
    {
        static constexpr usize WORD_COUNT = Storage::MAX_ENTRIES / 32;

        bool IsValid = false;
        u16 FocusId = 0;
        u32 MarkWords[WORD_COUNT] = {};
    };

    // Saves the focused row and the marked rows of `rows`. `focus` is a row index of `rows`, or not valid if `rows` is
    // empty.
    void CaptureCarry(SortCarry& carry, std::span<const Storage::Entry> rows, i32 focus, const MarkSet& marks);

    // Sets `focus` to the row of `rows` that has the saved focused entry, and marks the rows of the saved marks. `focus`
    // does not change if the entry is not in `rows`. The carry is not valid after this call.
    void ApplyCarry(SortCarry& carry, std::span<const Storage::Entry> rows, i32& focus, MarkSet& marks);

    // Call it before the frame thread takes the listing that the worker published. `rows` is the listing that is shown.
    // The carry saves the focus and the marks if the shown listing is ready and the worker published a listing.
    void BeginCarry(SortCarry& carry, std::span<const Storage::Entry> rows, i32 focus, const MarkSet& marks,
                    bool isReady, bool isUpdateWaiting);

    // Call it after the frame thread took the listing. `rows` is the listing that is shown. `isReady` is true if it is
    // ready. The carry is not valid after this call.
    void FinishCarry(SortCarry& carry, std::span<const Storage::Entry> rows, i32& focus, MarkSet& marks, bool isReady);
}
