#pragma once

#include "Core/FixedString.h"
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

    // `position` moved by `direction` steps on `axis`. The value stops at `PICTURE_POSITION_LIMIT` in both directions.
    [[nodiscard]] PicturePosition SteppedPosition(const PicturePosition& position, PositionAxis axis, i32 direction);

    // The number of one axis, as text.
    [[nodiscard]] Core::FixedString<8> AxisText(const PicturePosition& position, PositionAxis axis);

    // Both numbers as "x, y".
    [[nodiscard]] Core::FixedString<24> PositionText(const PicturePosition& position);
}
