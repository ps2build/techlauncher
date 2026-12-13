#pragma once

#include "Storage/Path.h"
#include "Storage/TransferRules.h"
#include "Storage/TreeSupport.h"

namespace Storage
{
    // The worker thread calls all functions here. They log a failure and return it. One replace runs at a time. A
    // replace puts the file `source` at `destination`, and `destination` is a file that exists. The old file is
    // removed only after a copy next to it has the same size and the same CRC-32. See ReplaceFlow.h for the stages.

    // `planned` is the measure of `source`. Nothing changes on the device until `StepReplace`.
    void BeginReplace(const Path& source, const Path& destination, const TreeStats& planned);

    // Does one block or one entry of the current stage. Returns `PENDING` while more steps are left. `DONE` means
    // that `destination` has the new file. `FAILED` means that the old file is still there, or that the new file is in
    // the temporary file next to it (the log has its path). `copyProgress` counts the bytes of the first copy.
    [[nodiscard]] TreeResult StepReplace(Transfer& copyProgress, Transfer& quiet);

    // Closes the files of a copy in progress. Call it at the end of each tick. Returns `PENDING` or `FAILED`.
    [[nodiscard]] TreeResult SuspendReplace();

    // True from the start of the removal of the old file to the verified final copy. A launch must not stop the replace
    // here, because the file would be missing under its name.
    [[nodiscard]] bool IsReplaceInCriticalSection();

    // Runs the steps of the critical stages without a stop check, for at most `milliseconds`. Returns the result of the
    // replace if it ended, and `PENDING` if the time ended first or if the replace left the critical stages. Call
    // `CancelReplace` after a `PENDING`.
    [[nodiscard]] TreeResult FinishReplaceCritical(Transfer& copyProgress, Transfer& quiet, u32 milliseconds);

    // True if the last replace left its temporary file on the device. The log has its path.
    [[nodiscard]] bool IsTemporaryLeftBehind();

    // Ends the replace that runs, for a launch, and removes the temporary file if the old file is not removed yet.
    void CancelReplace();
}
