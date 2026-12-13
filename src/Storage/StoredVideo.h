#pragma once

#include "Storage/Settings.h"

namespace Storage
{
    // Reads the config file in the folder of `program`, in one read, on the calling thread, and sets the fields of
    // `settings` that the first frames need: the video mode and the picture position. Only a program on "host:" is
    // read, because the other devices need the modules that the worker loads after the first frame. Call it before the
    // IOP reset, while the device of the loader answers. Returns false if the file is not read: use the defaults then.
    [[nodiscard]] bool ReadStoredDisplay(const char* program, Settings& settings);
}
