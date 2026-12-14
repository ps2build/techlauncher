#include "Platform/Pad.h"

#include "Core/Log.h"
#include "Platform/InputScriptPlayer.h"
#include "Platform/PadMapping.h"

#include <libpad.h>

namespace Platform
{
    namespace
    {
        constexpr int PORT = 0;
        constexpr int SLOT = 0;

        // libpad shares this buffer with the IOP. The size and the alignment are fixed by libpad.
        alignas(64) char padArea[256];

        struct RawPad
        {
            u16 Buttons = 0;
            bool IsReady = false;
            bool HasSticks = false;
            StickAxes Left;
            StickAxes Right;
        };

        u16 previousHeld = 0;
        u16 leftStick = 0;
        RepeatTimer dpadTimer;
        RepeatTimer scrollTimer;
        ReleaseGate bootGate;
        Button confirmButton = Button::CROSS;
        bool isAnalogRequested = false;
        bool isStarted = false;

        // The stick values are valid only in the DualShock mode.
        bool IsAnalog(const padButtonStatus& status)
        {
            return (status.mode >> 4) == PAD_TYPE_DUALSHOCK;
        }

        void RequestAnalogMode()
        {
            if (isAnalogRequested) return;

            isAnalogRequested = true;
            padSetMainMode(PORT, SLOT, PAD_MMODE_DUALSHOCK, PAD_MMODE_LOCK);
        }

        bool IsStateReady()
        {
            if (!isStarted) return false;

            const int state = padGetState(PORT, SLOT);

            static int loggedState = -1;
            if (state != loggedState)
            {
                loggedState = state;
                Core::Log("Pad: The state is %d", state);
            }

            return state == PAD_STATE_STABLE || state == PAD_STATE_FINDCTP1;
        }

        RawPad ReadRawPad()
        {
            RawPad raw;

            if (!IsStateReady())
            {
                isAnalogRequested = false;
                return raw;
            }

            raw.IsReady = true;

            padButtonStatus status = {};
            if (padRead(PORT, SLOT, &status) == 0) return raw;

            // The controller reports a pressed button as a 0 bit.
            raw.Buttons = static_cast<u16>(~status.btns);

            if (!IsAnalog(status))
            {
                RequestAnalogMode();
                return raw;
            }

            raw.HasSticks = true;
            raw.Left = {status.ljoy_h, status.ljoy_v};
            raw.Right = {status.rjoy_h, status.rjoy_v};
            return raw;
        }

        // The D-pad bits of the left stick, or 0 if the controller has no sticks.
        u16 LeftDirections(const RawPad& raw)
        {
            leftStick = raw.HasSticks ? StickDirections(raw.Left, leftStick) : 0;
            return leftStick;
        }

        RawPad ScriptedRawPad(const ScriptedPad& script)
        {
            RawPad raw;
            raw.IsReady = true;
            raw.Buttons = script.Buttons;
            raw.HasSticks = true;
            raw.Left = script.Left;
            raw.Right = script.Right;
            return raw;
        }

        u16 RightDirections(const RawPad& raw)
        {
            return raw.HasSticks ? StickDirections(raw.Right, scrollTimer.Previous) : 0;
        }
    }

    void SetConfirmButton(const Button button)
    {
        if (button == confirmButton) return;

        confirmButton = button;
        previousHeld = SwapConfirmButtons(previousHeld);
        dpadTimer.Previous = SwapConfirmButtons(dpadTimer.Previous);
        bootGate.Blocked = SwapConfirmButtons(bootGate.Blocked);
    }

    bool IsPadReady()
    {
        return IsStateReady();
    }

    void StartPad()
    {
        padInit(0);

        isAnalogRequested = false;
        if (padPortOpen(PORT, SLOT, padArea) == 0)
        {
            Core::Log("Pad: Failed to open controller port 1");
            return;
        }

        isStarted = true;
    }

    void StopPad()
    {
        if (!isStarted) return;

        isStarted = false;
        padPortClose(PORT, SLOT);
        padEnd();
    }

    PadState ReadPad()
    {
        const ScriptedPad script = AdvanceScript();
        const RawPad raw = script.IsActive ? ScriptedRawPad(script) : ReadRawPad();
        const u16 buttons = static_cast<u16>(raw.Buttons | LeftDirections(raw));

        PadState state;
        state.IsReady = raw.IsReady;
        state.Held = confirmButton == Button::CIRCLE ? SwapConfirmButtons(buttons) : buttons;
        const u16 counted = raw.IsReady ? AdvanceGate(bootGate, state.Held) : state.Held;
        state.Pressed = static_cast<u16>(state.Held & ~previousHeld & counted);

        const u16 dpadRepeat = AdvanceRepeat(dpadTimer, state.Held, REPEAT_DELAY, REPEAT_INTERVAL);
        const u16 scrollRepeat = AdvanceScroll(scrollTimer, RightDirections(raw));
        state.Repeated = static_cast<u16>((state.Pressed | dpadRepeat | scrollRepeat) & counted);

        previousHeld = state.Held;
        return state;
    }
}
