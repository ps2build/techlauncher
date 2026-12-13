#pragma once

#include "Gs/VideoMode.h"

namespace Storage
{
    // Reads the `video=` line of the config file in the folder of `program`, in one read, on the calling thread. Only a
    // program on "host:" is read, because the other devices need the modules that the worker loads after the first
    // frame. Call it before the IOP reset, while the device of the loader answers. Returns false if the file is not read
    // or has no valid `video=` line: use the default mode then.
    [[nodiscard]] bool ReadStoredVideoMode(const char* program, Gs::VideoModeId& id);
}
