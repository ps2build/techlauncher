#pragma once

#include "Core/Round.h"
#include "Core/Types.h"

namespace Core
{
    // Rounds half away from zero, as std::lround does, without the call into the C library.
    [[nodiscard]] constexpr i32 RoundToInt(const float value)
    {
        return static_cast<i32>(value >= 0.0f ? value + 0.5f : value - 0.5f);
    }
}
