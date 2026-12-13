#pragma once

#include "Gs/DrawList.h"
#include "Storage/FileOps.h"
#include "Ui/Fonts.h"

namespace Ui
{
    // The right end of the button strip while the worker copies, moves or removes files: the text, a bar and the
    // percent. Draws nothing if no operation is active.
    void DrawOperationReadout(Gs::DrawList& list, const Storage::OperationProgress& progress, const Fonts& fonts);

    // The right end of the button strip after an operation that failed, or that left a temporary file. Draws nothing for
    // another result.
    void DrawOperationResult(Gs::DrawList& list, Storage::OperationResult result, const Fonts& fonts);
}
