#pragma once

#include "Launch/SystemCnf.h"
#include "Storage/TextFile.h"

namespace Storage
{
    // Reads SYSTEM.CNF of the disc. The worker thread calls this function. The kind is `NONE` if the file is not there
    // or names no program. `result` tells which.
    [[nodiscard]] Launch::DiscBoot ReadDiscBoot(ReadResult& result);
    [[nodiscard]] Launch::DiscBoot ReadDiscBoot();

    // The worker thread calls this function one time in each tick. It reads SYSTEM.CNF after a disc becomes readable,
    // and again after a failed read, up to a limit. It forgets the title when the disc is not mounted.
    void ServiceDiscInfo();

    // The title ID of the readable disc, or an empty ID if it is not known yet. Any thread can call this function.
    [[nodiscard]] Launch::TitleId PublishedDiscTitle();

    // The last steps of the disc probe on the IOP, as short text for the screen.
    [[nodiscard]] Core::FixedString<64> DiscTraceText();
}
