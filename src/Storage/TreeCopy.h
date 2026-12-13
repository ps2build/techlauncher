#pragma once

#include "Storage/Path.h"
#include "Storage/TransferRules.h"
#include "Storage/TreeSupport.h"

namespace Storage
{
    // The worker thread calls all functions here. They log a failure and return it. One copy runs at a time.

    // Starts the copy of a file, or a folder and everything below it. `destination` must not exist. `planned` is the
    // measure of `source`. Nothing changes on the device until `StepCopy`.
    void BeginCopy(const Path& source, const Path& destination, const TreeStats& planned);

    // Copies one block or opens one entry. Returns `PENDING` while more steps are left. If a step returns `FAILED` or
    // `STOPPED`, the function has removed the files and folders that this copy made. It does not touch anything that
    // existed before. After a launch request, a copy of more than `CLEANUP_ENTRY_LIMIT` entries stays as it is. A
    // removal that is already running stops at its next entry when a launch is requested, and logs what is left. If
    // the copy ends with fewer files or bytes than `planned`, the result is `FAILED`.
    [[nodiscard]] TreeResult StepCopy(Transfer& transfer);

    // Closes the files and the memory card folders of the copy and keeps the place in them. Call it at the end of each
    // tick. The next `StepCopy` reopens them. Returns `PENDING`, or `FAILED` if a file cannot be closed or written. On
    // `FAILED` the copy is ended and cleaned up. A file or a folder that cannot be reopened ends the next `StepCopy`
    // with `FAILED`, with the same cleanup.
    [[nodiscard]] TreeResult SuspendCopy();

    // Ends the copy that runs, as for `STOPPED`, for a launch. Closes all handles. If the copy made more than
    // `CLEANUP_ENTRY_LIMIT` entries, it leaves them on the device and logs what is left.
    void CancelCopy();
}
