#include "Motion/Activity.h"

namespace Motion
{
    namespace
    {
        bool isNoted = false;
    }

    void NoteMoving()
    {
        isNoted = true;
    }

    bool TakeMoving()
    {
        const bool wasNoted = isNoted;

        isNoted = false;
        return wasNoted;
    }
}
