#pragma once

#include "Core/Types.h"
#include "Gs/Display.h"

namespace Platform
{
    // Decides which frames the frame thread draws. After the last change, the gate lets one more frame for each frame
    // buffer through, thus all buffers hold the same picture before the output goes idle.
    class DirtyGate
    {
    public:
        // True if the frame must be drawn and shown.
        [[nodiscard]] bool ShouldDraw(bool isDirty);

        // The next frames are drawn, also if nothing changed. Use it after something else wrote to the buffers.
        void Invalidate() { _remaining = Gs::BUFFER_COUNT; }

    private:
        u32 _remaining = Gs::BUFFER_COUNT;
    };
}
