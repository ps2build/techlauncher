#pragma once

#include "Storage/Path.h"
#include "Storage/TreeSupport.h"

namespace Storage
{
    // The worker thread calls all functions here. They log a failure and return it. One delete runs at a time.

    // Starts the removal of a file, or a folder and everything below it. Nothing changes on the device until
    // `StepDelete`. The walk opens a folder only to read its first entry and closes it at once, thus it holds no
    // folder handle between two entries, and no handle while it goes into a sub-folder.
    void BeginDelete(const Path& path);

    // Removes one entry. Returns `PENDING` while more entries are left. A path that is cut, or a tree below the depth
    // limit `MAX_TREE_DEPTH`, ends the delete with `FAILED` before it removes anything through that path. A file whose
    // remove call fails counts as removed if the path does not exist after the call.
    [[nodiscard]] TreeResult StepDelete(Transfer& transfer);

    // Forgets the delete that runs. Nothing is open between two steps, thus it closes nothing.
    void CancelDelete();

    // Removes the tree to its end. `shouldStop` is called before each entry and can be null. The result is `DONE`,
    // `FAILED` or `STOPPED`. After `STOPPED` or `FAILED`, the entries that are left stay on the device. Do not call it
    // while a delete runs.
    [[nodiscard]] TreeResult RemoveTree(const Path& path, bool (*shouldStop)());
}
