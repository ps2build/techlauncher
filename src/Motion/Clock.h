#pragma once

#include "Core/Types.h"

namespace Motion
{
    // The number of video fields since the program started. It wraps after 2 years at 60 fields per second.
    using Field = u32;

    // Sets the number of fields in one second. The default is 59.94.
    void SetFieldRate(float fieldsPerSecond);

    // Moves the clock on by `elapsedFields`. A longer stop than 4 fields counts as 4 fields, so a stall does not skip a
    // motion. Call it one time for each loop, before the screens update.
    void Tick(u32 elapsedFields);

    [[nodiscard]] Field Now();

    // The same count without the limit of `Tick`: it counts every field, also the fields of a long stop. Timeouts use
    // it, so that they last the same time on the clock of the wall.
    [[nodiscard]] Field WallNow();

    // The number of fields in `seconds`.
    [[nodiscard]] float FieldsIn(float seconds);

    // The time of the last step of the clock, in seconds.
    [[nodiscard]] float StepSeconds();

    // The time of `fields` fields, in seconds.
    [[nodiscard]] float SecondsIn(float fields);
}
