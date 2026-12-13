#pragma once

#include "Core/Types.h"

namespace Assets
{
    inline constexpr u32 BLUE_NOISE_SIZE = 64;

    // A blue-noise threshold matrix that wraps at its edges. Each value is a rank from 0 to 4095.
    extern const u16 BLUE_NOISE[BLUE_NOISE_SIZE * BLUE_NOISE_SIZE];
}
