#pragma once

namespace Motion
{
    // A motion calls this function when it starts and in each sample that will differ in the next field. The frame
    // gate keeps drawing while a field has the note.
    void NoteMoving();

    // Returns true if a motion noted since the last call.
    [[nodiscard]] bool TakeMoving();
}
