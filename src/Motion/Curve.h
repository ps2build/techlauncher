#pragma once

namespace Motion
{
    // A CSS cubic-bezier(x1, y1, x2, y2) timing function. The curve starts at (0, 0) and ends at (1, 1).
    struct Curve
    {
        float X1;
        float Y1;
        float X2;
        float Y2;
    };

    inline constexpr Curve LINEAR = {0.0f, 0.0f, 1.0f, 1.0f};

    // The CSS keyword ease-in-out.
    inline constexpr Curve EASE_IN_OUT = {0.42f, 0.0f, 0.58f, 1.0f};

    // The CSS keyword ease-out.
    inline constexpr Curve EASE_OUT = {0.0f, 0.0f, 0.58f, 1.0f};

    // The part of the way from the start value to the end value after `progress` of the time, from 0 to 1.
    [[nodiscard]] float Ease(const Curve& curve, float progress);

    // 0 to 1 to 0 over `progress` from 0 to 1, with `curve` on each half.
    [[nodiscard]] float Swing(const Curve& curve, float progress);
}
