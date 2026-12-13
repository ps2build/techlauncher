#include "Platform/DirtyGate.h"

namespace Platform
{
    bool DirtyGate::ShouldDraw(const bool isDirty)
    {
        if (isDirty) Invalidate();
        if (_remaining == 0) return false;

        _remaining--;
        return true;
    }
}
