#pragma once

#include "Core/Types.h"

namespace Core
{
    // Receives each log line without its line break. Any thread can call it.
    using LogSink = void (*)(const char* text, usize length);

    // Start each message with the subsystem tag: "Storage: ...".
    void Log(const char* format, ...) __attribute__((format(printf, 1, 2)));

    // Sends the lines of `Log` also to `sink`. Set it before the threads start.
    void SetLogSink(LogSink sink);
}
