#pragma once

#include "Core/Types.h"

namespace Storage
{
    // Keeps a log line for the log file. Any thread can call it. Lines that do not fit in the buffer are dropped.
    void RecordLogLine(const char* text, usize length);

    // The worker calls this function. The log file is `mc0:/LAUNCHER.LOG`. It is written only if it exists when
    // memory card 1 is ready for the first time. Then the file is cleared and gets the kept lines every few seconds.
    void ServiceLogFile();
}
