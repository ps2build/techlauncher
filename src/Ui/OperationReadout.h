#pragma once

#include "Gs/DrawList.h"
#include "Motion/Tween.h"
#include "Storage/FileOps.h"
#include "Ui/Fonts.h"

#include <string_view>

namespace Ui
{
    // The fades of the right end of the button strip.
    struct OperationReadoutState
    {
        // The fill of the bar, from 0 to 1.
        Motion::Tween<1> Fill;

        // The opacity of the text while an operation runs.
        Motion::Tween<1> Shown;

        // The opacity of the result text.
        Motion::Tween<1> ResultShown;

        bool WasActive = false;
    };

    // The text after an operation that failed, skipped items or left a temporary file. The text is empty for another
    // result. `reason` is the text of `ReasonOfLastOperation`.
    [[nodiscard]] std::string_view ResultTextOf(Storage::OperationResult result, std::string_view reason);

    // Starts the fades when an operation starts, when its percent changes, and when a result appears. Call it one time
    // for each loop. `resultText` is empty if the screen shows no result.
    void UpdateOperationReadout(OperationReadoutState& state, const Storage::OperationProgress& progress,
                                std::string_view resultText);

    // The width of the readout while an operation is active. It is 0 if no operation is active.
    [[nodiscard]] i32 MeasureOperationReadout(const Storage::OperationProgress& progress, const Fonts& fonts);

    // The right end of the button strip while the worker copies, moves or removes files: the text, a bar and the
    // percent. Draws nothing if no operation is active.
    void DrawOperationReadout(Gs::DrawList& list, const OperationReadoutState& state,
                              const Storage::OperationProgress& progress, const Fonts& fonts);

    // The right end of the button strip after an operation that failed, skipped items or left a temporary file. Draws
    // nothing if `text` is empty.
    void DrawOperationResult(Gs::DrawList& list, const OperationReadoutState& state, std::string_view text,
                             const Fonts& fonts);
}
