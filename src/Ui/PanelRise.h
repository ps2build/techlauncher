#pragma once

#include "Core/Types.h"
#include "Motion/Tween.h"

#include <cmath>

namespace Ui
{
    // An overlay panel settles into its place from a short distance. A panel that did not start `Rise` is in place.
    inline void StartRise(Motion::Tween<1>& rise)
    {
        Motion::Settle(rise, Motion::Values<1>{1.0f});
        Motion::Start(rise, Motion::Token::PANEL_OPEN, Motion::Values<1>{0.0f});
    }

    // The distance in pixels from the place of the panel, now. `pixels` is the distance at the start.
    [[nodiscard]] inline i32 RiseOffset(const Motion::Tween<1>& rise, const i32 pixels)
    {
        return static_cast<i32>(std::lround(static_cast<float>(pixels) * Motion::ValueOf(rise)[0]));
    }
}
