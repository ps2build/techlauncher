#include "Core/Log.h"

#include <cstdarg>
#include <cstdio>

namespace Core
{
    void Log(const char* format, ...)
    {
        va_list arguments;
        va_start(arguments, format);

        std::vprintf(format, arguments);
        std::putchar('\n');

        va_end(arguments);
    }
}
