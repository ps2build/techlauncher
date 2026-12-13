#pragma once

#include "Core/Types.h"
#include "Storage/FolderAccess.h"
#include "Storage/Path.h"

#include <string_view>

namespace Storage
{
    enum class TreeResult : u8
    {
        DONE,
        FAILED,

        // `ShouldStop` returned true before a step.
        STOPPED,

        // The step ended, and more steps are left.
        PENDING,
    };

    // The state of one transfer. The worker thread uses it.
    struct Transfer
    {
        u64 BytesDone = 0;

        // Called after each block and at the start of each file. `name` is the file that the transfer works on. Can be
        // null.
        void (*OnProgress)(std::string_view name, u64 bytesDone) = nullptr;

        // Called before each step. If it returns true, the transfer ends and cleans up. Can be null.
        bool (*ShouldStop)() = nullptr;
    };

    // What a copy did up to now.
    struct TreeTotals
    {
        u32 Files = 0;
        u64 Bytes = 0;
    };

    [[nodiscard]] bool IsNavigationEntry(std::string_view name);

    // Logs a failure and returns false.
    [[nodiscard]] bool ReadDetails(const Path& path, EntryInfo& info);

    void ReportTransfer(const Transfer& transfer, const Path& file);

    [[nodiscard]] bool IsStopRequested(const Transfer& transfer);

    // Removes one file. The fileio service of the IOP falls through from remove to mkdir on every device, thus the
    // removal can leave an empty folder with the name of the file. The function removes that folder.
    [[nodiscard]] bool RemoveFileEntry(const char* path);
}
