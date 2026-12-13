#pragma once

namespace Ui
{
    // Makes the colours and the motion follow the settings in use. Call it one time for each frame. A change of the
    // colour set computes the chrome of the frame again, which takes a part of a second.
    void ApplyAppearance();

    // True if the setting "Motion" is "Reduced". Then the cube turns, the sway of the Home scene, the sweep and the
    // spinners stand still.
    [[nodiscard]] bool IsMotionReduced();
}
