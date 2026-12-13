#pragma once

#include "Core/Types.h"
#include "Platform/Pad.h"

namespace Platform
{
    // The axes of a stick as libpad reports them: 0 to 255, with 128 in the centre. Up and left are the low values.
    struct StickAxes
    {
        u8 Horizontal = 128;
        u8 Vertical = 128;
    };

    inline constexpr i32 STICK_CENTRE = 128;

    // A direction starts when the stick is this far from the centre, and it stays until the stick is closer than
    // `STICK_RELEASE`. The units are the raw axis steps.
    inline constexpr i32 STICK_ENGAGE = 64;
    inline constexpr i32 STICK_RELEASE = 40;

    // The repeat times of the D-pad and the left stick, and of the right stick, in frames.
    inline constexpr u32 REPEAT_DELAY = 18;
    inline constexpr u32 REPEAT_INTERVAL = 4;
    inline constexpr u32 SCROLL_DELAY = 8;
    inline constexpr u32 SCROLL_INTERVAL = 2;

    struct RepeatTimer
    {
        u16 Previous = 0;
        u32 HeldFrames = 0;
    };

    // The axis values of a stick position from -100 to 100, 128 in the centre. A positive `y` is up, thus a lower axis
    // value.
    [[nodiscard]] StickAxes AxesOf(i32 x, i32 y);

    // The D-pad bits that the stick holds. `previous` is the result of the last call. If both axes are past the
    // threshold, only the axis that is farther from the centre counts.
    [[nodiscard]] u16 StickDirections(StickAxes axes, u16 previous);

    // Returns `buttons` with the bits of Cross and Circle exchanged.
    [[nodiscard]] u16 SwapConfirmButtons(u16 buttons);

    // Returns `held` on the frames where a held button repeats, and 0 on the other frames. Call it one time for each
    // frame.
    [[nodiscard]] u16 AdvanceRepeat(RepeatTimer& timer, u16 held, u32 delay, u32 interval);

    // The buttons that start in this frame, and then repeat at `SCROLL_INTERVAL` after `SCROLL_DELAY`.
    [[nodiscard]] u16 AdvanceScroll(RepeatTimer& timer, u16 held);
}
