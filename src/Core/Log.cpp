#include "Core/Log.h"

#include <algorithm>
#include <cstdarg>
#include <cstdio>

namespace Core
{
    namespace
    {
        constexpr usize LINE_BYTES = 256;

        LogSink logSink = nullptr;
    }

    void Log(const char* format, ...)
    {
        char line[LINE_BYTES];

        va_list arguments;
        va_start(arguments, format);
        const int length = std::vsnprintf(line, sizeof line, format, arguments);
        va_end(arguments);

        std::puts(line);

        if (logSink != nullptr && length > 0) logSink(line, std::min(static_cast<usize>(length), sizeof line - 1));
    }

    void SetLogSink(const LogSink sink)
    {
        logSink = sink;
    }
}
