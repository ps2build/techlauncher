#include "Ui/AnimationNote.h"

#include "Motion/Activity.h"

namespace Ui
{
    void NoteAnimation()
    {
        Motion::NoteMoving();
    }

    bool TakeAnimationNote()
    {
        return Motion::TakeMoving();
    }
}
