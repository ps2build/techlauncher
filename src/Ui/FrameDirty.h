#pragma once

#include "Platform/DirtyGate.h"
#include "Platform/Pad.h"
#include "Ui/Shell.h"

namespace Ui
{
    // Tells the frame thread if the picture can change. Home and Apps always draw. The other screens draw after an
    // input, a change in the data that the worker published, a running motion, and then once for each frame buffer.
    class FrameDirty
    {
    public:
        // Call this function one time for each frame, after `UpdateShell`.
        [[nodiscard]] bool NeedsDraw(const ShellState& shell, Platform::PadState pad);

        // Draws the next frames, also if nothing changed. Use it after something else wrote to the frame buffers.
        void Invalidate();

    private:
        Platform::DirtyGate _gate;
        u64 _lastSignature = 0;
        u16 _lastHeld = 0;
        bool _hasSignature = false;
    };
}
