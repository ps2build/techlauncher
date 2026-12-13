#pragma once

namespace Ui
{
    // A draw function that shows a motion calls this function. The frame gate keeps drawing while a frame has the note.
    void NoteAnimation();

    // Returns true if a draw function noted a motion since the last call.
    [[nodiscard]] bool TakeAnimationNote();
}
