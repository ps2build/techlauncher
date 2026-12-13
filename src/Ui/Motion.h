#pragma once

#include "Core/Types.h"

namespace Ui
{
    // The display shows one field for each frame. The 1080i mode runs at 59.94 fields per second. The code uses 60.
    inline constexpr i32 FRAMES_PER_SECOND = 60;

    // The number of whole frames in `seconds`, rounded to the nearest frame.
    [[nodiscard]] constexpr i32 FramesOf(const float seconds)
    {
        return static_cast<i32>(seconds * static_cast<float>(FRAMES_PER_SECOND) + 0.5f);
    }

    // The part of a turn that a motion has done after `frame` frames, from 0 up to but not including 1.
    [[nodiscard]] constexpr float TurnsAt(const u32 frame, const float secondsPerTurn)
    {
        const u32 period = static_cast<u32>(secondsPerTurn * static_cast<float>(FRAMES_PER_SECOND) + 0.5f);

        return static_cast<float>(frame % period) / static_cast<float>(period);
    }

    // The part of a turn that a motion adds in one frame.
    [[nodiscard]] constexpr float TurnsPerFrame(const float secondsPerTurn)
    {
        return 1.0f / (secondsPerTurn * static_cast<float>(FRAMES_PER_SECOND));
    }
}
