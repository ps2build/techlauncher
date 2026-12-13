#pragma once

#include "Gs/VideoMode.h"

namespace Gs
{
    // The frame thread asks for a video mode for this run only. The setting in the config file does not change.

    // The mode on screen now.
    [[nodiscard]] VideoModeId ActiveModeId();

    // Asks for `id`. A later request replaces an earlier request that `TakeVideoRequest` did not take.
    void RequestVideoMode(VideoModeId id);

    // Returns true, with the requested mode in `id`, one time for each request.
    [[nodiscard]] bool TakeVideoRequest(VideoModeId& id);
}
