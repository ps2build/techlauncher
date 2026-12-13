#include "Platform/InputScriptPlayer.h"

#include "Core/Log.h"

namespace Platform
{
    namespace
    {
        // The worker sets `pending` and the frame thread reads it. The threads share one core, and a pointer write is
        // one store.
        const Script* volatile pending = nullptr;

        const Script* active = nullptr;
        usize nextCommand = 0;
        u32 remaining = 0;
        u32 frame = 0;
        bool isFinished = false;
        ScriptCommand current;

        void Finish()
        {
            Core::Log("Script: end at frame %u", static_cast<unsigned>(frame));
            isFinished = true;
        }

        // Runs the commands that take no frames. Returns false if the script ended.
        bool FetchTimedCommand()
        {
            while (nextCommand < active->Count)
            {
                const ScriptCommand& command = active->Commands[nextCommand];
                nextCommand++;

                if (command.Kind == ScriptKind::END) break;

                if (command.Kind == ScriptKind::MARK)
                {
                    Core::Log("Script: %s at frame %u", command.Text.CStr(), static_cast<unsigned>(frame));
                    continue;
                }

                current = command;
                remaining = command.Frames + (command.Kind == ScriptKind::PRESS ? 1 : 0);
                return true;
            }

            Finish();
            return false;
        }

        ScriptedPad OutputOfCurrent()
        {
            ScriptedPad pad;
            pad.IsActive = true;

            // A press ends with one released frame, thus two presses in a row are two presses.
            const bool isReleaseFrame = current.Kind == ScriptKind::PRESS && remaining == 1;

            if (current.Kind == ScriptKind::PRESS || current.Kind == ScriptKind::HOLD)
            {
                pad.Buttons = isReleaseFrame ? 0 : current.Buttons;
            }

            if (current.Kind == ScriptKind::STICK)
            {
                (current.IsRightStick ? pad.Right : pad.Left) = AxesOf(current.X, current.Y);
            }

            return pad;
        }

        bool IsScriptRunning()
        {
            if (isFinished) return false;

            if (active == nullptr)
            {
                active = pending;
                if (active == nullptr) return false;

                Core::Log("Script: start with %u commands", static_cast<unsigned>(active->Count));
            }

            return true;
        }
    } // namespace

    void StartScript(const Script& script)
    {
        pending = &script;
    }

    ScriptedPad AdvanceScript()
    {
        if (!INPUT_SCRIPT_ENABLED || !IsScriptRunning()) return {};

        if (remaining == 0 && !FetchTimedCommand()) return {};

        const ScriptedPad pad = OutputOfCurrent();
        remaining--;
        frame++;
        return pad;
    }
} // namespace Platform
