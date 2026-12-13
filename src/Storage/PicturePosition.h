#pragma once

#include "Core/FixedString.h"
#include "Gs/VideoMode.h"
#include "Storage/Settings.h"

// The picture position of the Display settings.
namespace Storage
{
    enum class PositionAxis : u8
    {
        X,
        Y,
        COUNT,
    };

    // `position` moved by `direction` steps on `axis`. The value stops at the limits. A value that is outside the
    // limits goes to the nearest limit.
    [[nodiscard]] PicturePosition SteppedPosition(const PicturePosition& position, PositionAxis axis, i32 direction,
                                                  const Gs::PictureLimits& limits);

    // The number of one axis, as text.
    [[nodiscard]] Core::FixedString<8> AxisText(const PicturePosition& position, PositionAxis axis);
}
