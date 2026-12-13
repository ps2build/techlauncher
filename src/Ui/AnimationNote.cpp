#include "Ui/AnimationNote.h"

namespace Ui
{
    namespace
    {
        bool isNoted = false;
    }

    void NoteAnimation()
    {
        isNoted = true;
    }

    bool TakeAnimationNote()
    {
        const bool wasNoted = isNoted;

        isNoted = false;
        return wasNoted;
    }
}
