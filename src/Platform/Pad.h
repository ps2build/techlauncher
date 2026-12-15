#pragma once

#include "Core/Types.h"

namespace Platform
{
    enum class Button : u16
    {
        SELECT = 0x0001,
        L3 = 0x0002,
        R3 = 0x0004,
        START = 0x0008,
        UP = 0x0010,
        RIGHT = 0x0020,
        DOWN = 0x0040,
        LEFT = 0x0080,
        L2 = 0x0100,
        R2 = 0x0200,
        L1 = 0x0400,
        R1 = 0x0800,
        TRIANGLE = 0x1000,
        CIRCLE = 0x2000,
        CROSS = 0x4000,
        SQUARE = 0x8000,
    };

    struct PadState
    {
        u16 Held = 0;
        u16 Pressed = 0;

        // Pressed, and then again at intervals while the button stays held. Use this to move the focus.
        u16 Repeated = 0;

        // True if the controller answered in this frame. The buttons of a controller that is not ready are not held.
        bool IsReady = false;

        [[nodiscard]] bool IsHeld(const Button button) const { return (Held & static_cast<u16>(button)) != 0; }
        [[nodiscard]] bool WasPressed(const Button button) const { return (Pressed & static_cast<u16>(button)) != 0; }
        [[nodiscard]] bool DidRepeat(const Button button) const { return (Repeated & static_cast<u16>(button)) != 0; }
    };

    // The button that confirms. `ReadPad` reports Cross for it, and Circle for the back button, if the button is Cross.
    // If the button is Circle, `ReadPad` reports the two buttons exchanged. A change of the button exchanges the two
    // buttons in the held history too, thus a held button does not report a new press. The left stick moves like the D-pad. The
    // right stick adds fast repeats of the directions to `Repeated`.
    void SetConfirmButton(Button button);

    // True when the controller in port 1 answers. Does not block. False if `StartPad` did not run.
    [[nodiscard]] bool IsPadReady();

    // Call `StartPad` only after the controller modules are on the IOP. `StopPad` does nothing if the pad did not start.
    void StartPad();
    void StopPad();

    // Does not block. If the controller is not ready, no button is held. A button that is held when the controller
    // becomes ready stays in `Held`, but gives no `Pressed` and no `Repeated` until it is released once. Call this
    // function one time for each frame.
    [[nodiscard]] PadState ReadPad();
}
