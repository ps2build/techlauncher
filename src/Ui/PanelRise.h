#pragma once

#include "Core/Round.h"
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

    // A panel that closes moves back out with the same move and the opposite direction. It stays drawn until the
    // move ends, but it takes no input.
    inline void StartSink(Motion::Tween<1>& rise)
    {
        Motion::Settle(rise, Motion::Values<1>{0.0f});
        Motion::Start(rise, Motion::Token::PANEL_OPEN, Motion::Values<1>{1.0f});
    }

    // True while the panel is open or moves out after it closed.
    [[nodiscard]] inline bool IsPanelDrawn(const bool isOpen, const Motion::Tween<1>& rise)
    {
        return isOpen || Motion::IsRunning(rise);
    }

    // The distance in pixels from the place of the panel, now. `pixels` is the distance at the start.
    [[nodiscard]] inline i32 RiseOffset(const Motion::Tween<1>& rise, const i32 pixels)
    {
        return Core::RoundToInt(static_cast<float>(pixels) * Motion::ValueOf(rise)[0]);
    }
}
