#pragma once

#include "Core/FixedString.h"

namespace Storage
{
    // The stages of a safe replace of one file. The old file stays until a verified copy of the new file exists next
    // to it. No device of this program can rename a file, thus the last stages copy the temporary file to the final
    // name, compare the two copies, and remove the temporary file. The new file is then on the device twice, and the
    // room check counts it (`ReplaceRoomNeeded`). `REMOVE_FINAL` removes a final copy that failed the comparison.
    // TODO: Rename the temporary file instead of `COPY_FINAL`, `VERIFY_FINAL` and `REMOVE_TEMP` on a device that gets a
    // rename.
    enum class ReplaceStage : u8
    {
        COPY_TEMP,
        VERIFY,
        REMOVE_OLD,
        COPY_FINAL,
        VERIFY_FINAL,
        REMOVE_FINAL,
        REMOVE_TEMP,
        DISCARD_TEMP,
        ENDED,
    };

    enum class ReplaceOutcome : u8
    {
        // The new file has the final name.
        REPLACED,

        // The old file was not touched, and the temporary file is removed.
        OLD_KEPT,

        // The old file is removed and the copy to the final name failed. The temporary file has the new data.
        TEMP_KEPT,
    };

    struct ReplaceFlow
    {
        ReplaceStage Stage = ReplaceStage::COPY_TEMP;
        ReplaceOutcome Outcome = ReplaceOutcome::OLD_KEPT;
        bool IsOldRemoved = false;
    };

    // Moves to the stage after the current one. `succeeded` is the result of the work of the current stage.
    void FinishStage(ReplaceFlow& flow, bool succeeded);

    // Moves to the stage that ends the replace after a stop. The copy of a stage that stopped has cleaned up.
    void AbortReplace(ReplaceFlow& flow);

    [[nodiscard]] bool IsReplaceEnded(const ReplaceFlow& flow);

    // True in the stages between the start of the removal of the old file and the verified final copy. A stop in these
    // stages loses the file under its name, thus the worker finishes them first.
    [[nodiscard]] bool IsReplaceCritical(const ReplaceFlow& flow);

    // The name of the temporary file, for `attempt` 0 to 9999. The name is valid on each device.
    [[nodiscard]] Core::FixedString<16> TemporaryName(u32 attempt);
}
