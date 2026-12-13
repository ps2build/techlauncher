#include "Storage/PicturePosition.h"

#include <algorithm>
#include <cstdio>

namespace Storage
{
    namespace
    {
        i32 Clamped(const i32 value)
        {
            return std::clamp(value, -PICTURE_POSITION_LIMIT, PICTURE_POSITION_LIMIT);
        }
    }

    PicturePosition SteppedPosition(const PicturePosition& position, const PositionAxis axis, const i32 direction)
    {
        PicturePosition result = position;

        if (axis == PositionAxis::X) result.X = Clamped(position.X + direction);
        if (axis == PositionAxis::Y) result.Y = Clamped(position.Y + direction);

        return result;
    }

    Core::FixedString<8> AxisText(const PicturePosition& position, const PositionAxis axis)
    {
        char buffer[8];

        const i32 value = axis == PositionAxis::X ? position.X : position.Y;

        std::snprintf(buffer, sizeof(buffer), "%d", static_cast<int>(value));
        return Core::FixedString<8>(buffer);
    }

    Core::FixedString<24> PositionText(const PicturePosition& position)
    {
        Core::FixedString<24> text(AxisText(position, PositionAxis::X).View());

        text.Append(", ");
        text.Append(AxisText(position, PositionAxis::Y).View());
        return text;
    }
}
