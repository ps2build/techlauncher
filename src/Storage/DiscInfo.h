#pragma once

#include "Launch/SystemCnf.h"

namespace Storage
{
    // Reads SYSTEM.CNF of the disc. The worker thread calls this function. The kind is `NONE` if the file is not there
    // or names no program.
    [[nodiscard]] Launch::DiscBoot ReadDiscBoot();

    // The worker thread calls this function one time in each tick. It reads SYSTEM.CNF one time after a disc becomes
    // readable, and forgets it when the disc is not readable.
    void ServiceDiscInfo();

    // The title ID of the readable disc, or an empty ID if it is not known yet. Any thread can call this function.
    [[nodiscard]] Launch::TitleId PublishedDiscTitle();
}
