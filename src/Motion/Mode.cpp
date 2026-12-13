#include "Motion/Mode.h"

namespace Motion
{
    namespace
    {
        Mode current = Mode::FULL;
    }

    void SetMode(const Mode mode)
    {
        current = mode;
    }

    bool IsReduced()
    {
        return current == Mode::REDUCED;
    }
}
