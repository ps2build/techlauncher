#include "Gs/VideoMode.h"

namespace Gs
{
    namespace
    {
        constexpr i32 SPAN_SUBPIXELS = 16;

        i32 FloorDivide(const i32 value, const i32 divisor)
        {
            const i32 quotient = value / divisor;

            return value % divisor != 0 && value < 0 ? quotient - 1 : quotient;
        }

        i32 FloorScaled(const i32 value, const ScaleAxis axis)
        {
            return FloorDivide(value * axis.Numerator, axis.Denominator);
        }

        i32 CeilScaled(const i32 value, const ScaleAxis axis)
        {
            return -FloorDivide(-value * axis.Numerator, axis.Denominator);
        }
    }

    bool FindModeByName(const std::string_view name, VideoModeId& id)
    {
        for (usize i = 0; i < VIDEO_MODE_COUNT; i++)
        {
            if (VIDEO_MODES[i].Name != name) continue;

            id = static_cast<VideoModeId>(i);
            return true;
        }

        return false;
    }

    SpriteSpan SnapSpan(const i32 start, const i32 end, const ScaleAxis axis)
    {
        if (axis.Numerator == axis.Denominator) return {start * SPAN_SUBPIXELS, end * SPAN_SUBPIXELS};

        const i32 first = FloorDivide(start * axis.Numerator * 2 + axis.Denominator, axis.Denominator * 2);
        i32 last = FloorDivide(end * axis.Numerator * 2 + axis.Denominator, axis.Denominator * 2);

        if (end > start && last <= first) last = first + 1;

        return {first * SPAN_SUBPIXELS, last * SPAN_SUBPIXELS};
    }

    i32 HalfPixelInTexels(const i32 texels, const SpriteSpan span)
    {
        const i32 length = span.End - span.Start;
        if (length <= 0) return 0;

        return (texels * SPAN_SUBPIXELS * SPAN_SUBPIXELS / 2 + length / 2) / length;
    }

    i32 ScaleFine(const i32 value, const ScaleAxis axis)
    {
        if (axis.Numerator == axis.Denominator) return value;

        return FloorDivide(value * axis.Numerator * 2 + axis.Denominator, axis.Denominator * 2);
    }

    Scissor ScaleScissor(const VideoMode& mode, const i32 x, const i32 y, const i32 width, const i32 height)
    {
        const ScaleAxis scaleX = ScaleXOf(mode);
        const ScaleAxis scaleY = ScaleYOf(mode);

        return {FloorScaled(x, scaleX), CeilScaled(x + width, scaleX) - 1, FloorScaled(y, scaleY),
                CeilScaled(y + height, scaleY) - 1};
    }
}
