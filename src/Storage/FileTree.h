#pragma once

#include "Core/Types.h"
#include "Storage/Path.h"
#include "Storage/TransferRules.h"
#include "Storage/TreeSupport.h"

namespace Storage
{
    // The worker thread calls all functions here. They log a failure and return it.

    // Measures a file, or a folder and everything below it. `shouldStop` is called before each entry and can be null.
    // The result is `DONE`, `FAILED` or `STOPPED`. On a memory card, the function holds one folder handle at a time.
    // If a memory card folder has more than `MAX_CARD_SUBFOLDERS` sub-folders, the result is `DONE` with
    // `IsTooWide` set, and the plan skips the item.
    [[nodiscard]] TreeResult MeasureTree(const Path& path, TreeStats& stats, bool (*shouldStop)());

    // True if something has this path.
    [[nodiscard]] bool PathExists(const Path& path);

    // True if this path is a file and not a folder.
    [[nodiscard]] bool IsFile(const Path& path);

    // Makes one folder. The parent folder must exist. Logs a failure and returns false.
    [[nodiscard]] bool MakeFolder(const Path& path);

    // Returns false if the device cannot tell how much room it has. A device that the monitor serves gives a new
    // reading, and the function waits for it. It does not start the first reading of a USB volume.
    [[nodiscard]] bool FreeSpaceOf(const Path& path, u64& free);
}
