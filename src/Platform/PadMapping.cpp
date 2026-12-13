#include "Platform/PadMapping.h"

#include <cstdlib>

namespace Platform
{
    namespace
    {
        constexpr u16 CROSS = static_cast<u16>(Button::CROSS);
        constexpr u16 CIRCLE = static_cast<u16>(Button::CIRCLE);

        u8 AxisOf(const i32 centre, const i32 offset)
        {
            const i32 axis = centre + offset * 127 / 100;

            return static_cast<u8>(axis < 1 ? 1 : (axis > 255 ? 255 : axis));
        }

        i32 OffsetOf(const u8 axis)
        {
            return static_cast<i32>(axis) - STICK_CENTRE;
        }

        // The size that the offset must reach to count. A direction that is held already needs less.
        i32 ThresholdOf(const u16 previous, const Button low, const Button high, const i32 offset)
        {
            const u16 bit = static_cast<u16>(offset < 0 ? low : high);

            return (previous & bit) != 0 ? STICK_RELEASE : STICK_ENGAGE;
        }

        u16 BitOf(const i32 offset, const Button low, const Button high)
        {
            return static_cast<u16>(offset < 0 ? low : high);
        }
    }

    StickAxes AxesOf(const i32 x, const i32 y)
    {
        StickAxes axes;
        axes.Horizontal = AxisOf(STICK_CENTRE, x);
        axes.Vertical = AxisOf(STICK_CENTRE, -y);
        return axes;
    }

    u16 StickDirections(const StickAxes axes, const u16 previous)
    {
        const i32 horizontal = OffsetOf(axes.Horizontal);
        const i32 vertical = OffsetOf(axes.Vertical);

        const bool hasHorizontal =
            std::abs(horizontal) >= ThresholdOf(previous, Button::LEFT, Button::RIGHT, horizontal);
        const bool hasVertical = std::abs(vertical) >= ThresholdOf(previous, Button::UP, Button::DOWN, vertical);

        const bool usesHorizontal = hasHorizontal && (!hasVertical || std::abs(horizontal) > std::abs(vertical));
        const bool usesVertical = hasVertical && !usesHorizontal;

        u16 bits = 0;
        if (usesHorizontal) bits |= BitOf(horizontal, Button::LEFT, Button::RIGHT);
        if (usesVertical) bits |= BitOf(vertical, Button::UP, Button::DOWN);

        return bits;
    }

    u16 SwapConfirmButtons(const u16 buttons)
    {
        const u16 others = static_cast<u16>(buttons & ~(CROSS | CIRCLE));
        const u16 cross = (buttons & CROSS) != 0 ? CIRCLE : 0;
        const u16 circle = (buttons & CIRCLE) != 0 ? CROSS : 0;

        return static_cast<u16>(others | cross | circle);
    }

    u16 AdvanceRepeat(RepeatTimer& timer, const u16 held, const u32 delay, const u32 interval)
    {
        if (held == 0 || held != timer.Previous)
        {
            timer.HeldFrames = 0;
            timer.Previous = held;
            return 0;
        }

        timer.HeldFrames++;
        if (timer.HeldFrames < delay) return 0;

        return (timer.HeldFrames - delay) % interval == 0 ? held : 0;
    }

    u16 AdvanceGate(ReleaseGate& gate, const u16 held)
    {
        if (gate.FramesLeft > 0)
        {
            gate.FramesLeft--;
            gate.Blocked = static_cast<u16>(gate.Blocked | held);
        }
        else
        {
            gate.Blocked = static_cast<u16>(gate.Blocked & held);
        }

        return static_cast<u16>(held & ~gate.Blocked);
    }

    u16 AdvanceScroll(RepeatTimer& timer, const u16 held)
    {
        const u16 started = static_cast<u16>(held & ~timer.Previous);

        return static_cast<u16>(started | AdvanceRepeat(timer, held, SCROLL_DELAY, SCROLL_INTERVAL));
    }
}
