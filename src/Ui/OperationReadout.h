#pragma once

#include "Gs/DrawList.h"
#include "Storage/FileOps.h"
#include "Ui/Fonts.h"

#include <string_view>

namespace Ui
{
    // The width of the readout while an operation is active. It is 0 if no operation is active.
    [[nodiscard]] i32 MeasureOperationReadout(const Storage::OperationProgress& progress, const Fonts& fonts);

    // The right end of the button strip while the worker copies, moves or removes files: the text, a bar and the
    // percent. Draws nothing if no operation is active.
    void DrawOperationReadout(Gs::DrawList& list, const Storage::OperationProgress& progress, const Fonts& fonts);

    // The right end of the button strip after an operation that failed, skipped items or left a temporary file. `reason`
    // is the text of `ReasonOfLastOperation`. Draws nothing for another result.
    void DrawOperationResult(Gs::DrawList& list, Storage::OperationResult result, std::string_view reason,
                             const Fonts& fonts);
}
