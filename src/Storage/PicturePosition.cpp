#include "Storage/PicturePosition.h"

#include <algorithm>
#include <cstdio>

namespace Storage
{
    namespace
    {
        i32 Moved(const i32 value, const i32 direction, const i32 lowest, const i32 highest)
        {
            return std::clamp(std::clamp(value, lowest, highest) + direction, lowest, highest);
        }
    }

    PicturePosition SteppedPosition(const PicturePosition& position, const PositionAxis axis, const i32 direction,
                                    const Gs::PictureLimits& limits)
    {
        PicturePosition result = position;

        if (axis == PositionAxis::X) result.X = Moved(position.X, direction, limits.Min.X, limits.Max.X);
        if (axis == PositionAxis::Y) result.Y = Moved(position.Y, direction, limits.Min.Y, limits.Max.Y);

        return result;
    }

    Core::FixedString<8> AxisText(const PicturePosition& position, const PositionAxis axis)
    {
        char buffer[8];

        const i32 value = axis == PositionAxis::X ? position.X : position.Y;

        std::snprintf(buffer, sizeof(buffer), "%d", static_cast<int>(value));
        return Core::FixedString<8>(buffer);
    }
}
