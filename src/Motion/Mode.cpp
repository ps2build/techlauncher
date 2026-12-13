#include "Motion/Mode.h"

namespace Motion
{
    namespace
    {
        Mode current = Mode::FULL;
        bool isIconTurnOn = true;
    }

    void SetMode(const Mode mode)
    {
        current = mode;
    }

    bool IsReduced()
    {
        return current == Mode::REDUCED;
    }

    void SetIconTurn(const bool isOn)
    {
        isIconTurnOn = isOn;
    }

    bool IsIconTurnOn()
    {
        return isIconTurnOn;
    }
}
