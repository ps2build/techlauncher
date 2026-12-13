#pragma once

#include "Core/Types.h"

#include "Protocol.h"

namespace Storage
{
    inline constexpr u32 TABLE_READ_ATTEMPTS = 8;

    // Copies the table one word at a time. Each word is one read of the uncached mirror.
    inline void CopyTableWords(const volatile monitor_table& source, monitor_table& copy)
    {
        const volatile u32* const from = reinterpret_cast<const volatile u32*>(&source);
        u32* const to = reinterpret_cast<u32*>(&copy);

        for (usize i = 0; i < sizeof(monitor_table) / sizeof(u32); i++) to[i] = from[i];
    }

    // The IOP writes the table by one DMA. A table is complete if both sequence words have the same value, before and
    // after the copy. `copyTable` has the signature of `CopyTableWords`. Returns false if no attempt gave a complete
    // table. `copy` has no meaning then.
    template <typename CopyTable>
    [[nodiscard]] bool ReadTable(const volatile monitor_table& source, monitor_table& copy, CopyTable copyTable)
    {
        for (u32 attempt = 0; attempt < TABLE_READ_ATTEMPTS; attempt++)
        {
            const u32 head = source.sequence_head;
            copyTable(source, copy);
            const u32 tail = source.sequence_tail;

            if (head == tail && copy.sequence_head == head && copy.sequence_tail == head) return true;
        }

        return false;
    }

    [[nodiscard]] inline bool ReadTable(const volatile monitor_table& source, monitor_table& copy)
    {
        return ReadTable(source, copy, CopyTableWords);
    }
}
