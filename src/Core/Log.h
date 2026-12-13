#pragma once

namespace Core
{
    // Start each message with the subsystem tag: "Storage: ...".
    void Log(const char* format, ...) __attribute__((format(printf, 1, 2)));
}
