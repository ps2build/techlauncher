#pragma once

namespace Ui
{
    // Makes the colours, the motion, the icon animation and the picture position follow the settings in use. Call it
    // one time for each frame. A change of the colour set computes the chrome of the frame again, which takes a part
    // of a second.
    void ApplyAppearance();
}
