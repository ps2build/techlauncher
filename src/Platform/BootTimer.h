#pragma once

#include "Platform/BootTimeline.h"

namespace Platform
{
    // Reads the Count register and sets the time 0. Call this function first in `main`.
    void StartBootTimer();

    // Records the time of `milestone`. Only the frame thread calls this function.
    void MarkBoot(Milestone milestone);

    // Call this function one time for each frame. It prints one line for each milestone, one time, when all milestones
    // have a time or when the boot lasts more than 20 s. It prints nothing before that.
    void ReportBoot();
}
