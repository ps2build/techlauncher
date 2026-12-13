#pragma once

#include "Platform/InputScript.h"
#include "Platform/PadMapping.h"

namespace Platform
{
    struct ScriptedPad
    {
        // True while the script owns the pad. The values below are valid only then.
        bool IsActive = false;
        u16 Buttons = 0;
        StickAxes Left;
        StickAxes Right;
    };

    // The worker thread calls this function after it parsed the file. `script` must stay valid and unchanged for the
    // rest of the run. The frame thread starts to play it at its next call of `AdvanceScript`.
    void StartScript(const Script& script);

    // The frame thread calls this function one time for each frame, before the button mapping. Marks and the end
    // are logged here.
    [[nodiscard]] ScriptedPad AdvanceScript();

} // namespace Platform
