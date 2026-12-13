#pragma once

#include "Core/Types.h"

#include <string_view>

namespace Storage
{
    // The most entries (files and folders) that a stopped copy removes while the frame thread waits for the worker.
    // A removal on a memory card takes about 50 to 100 ms for each entry, thus the wait is below one second.
    inline constexpr u32 CLEANUP_ENTRY_LIMIT = 8;

    // What a copy made on the device up to now.
    struct PartialCopy
    {
        u32 Files = 0;
        u32 Folders = 0;
        u64 Bytes = 0;

        [[nodiscard]] u32 Entries() const;

        // A bounded removal is for a launch. It removes the copy only if the copy has `CLEANUP_ENTRY_LIMIT` entries
        // or fewer.
        [[nodiscard]] bool IsRemovable(bool isBounded) const;
    };

    // The place in the file that a copy keeps between two ticks. The input offset and the output size are the same.
    struct FileResume
    {
        u64 Offset = 0;

        void Advance(u64 bytes);

        // A reopened output file must have exactly the bytes that the copy wrote. Other sizes mean that the device
        // changed, for example a different card.
        [[nodiscard]] bool IsOutputSizeValid(u64 size) const;
    };

    enum class ResumeCheck : u8
    {
        MATCHED,

        // The folder has fewer entries than the copy consumed.
        TOO_FEW,

        // The last skipped entry is not the entry that the copy consumed last.
        CHANGED,
    };

    // Reads `count` entries with `next`. `next` returns the name of the entry, or null at the end of the folder. The
    // name of the last entry must be `lastName`, which is the name that the copy consumed last.
    template <typename Next>
    [[nodiscard]] ResumeCheck SkipToResume(const u32 count, const std::string_view lastName, Next next)
    {
        const char* name = nullptr;
        for (u32 i = 0; i < count; i++)
        {
            name = next();
            if (name == nullptr) return ResumeCheck::TOO_FEW;
        }

        if (count > 0 && std::string_view(name) != lastName) return ResumeCheck::CHANGED;

        return ResumeCheck::MATCHED;
    }
}
