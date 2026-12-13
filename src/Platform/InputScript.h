#pragma once

// Debug input script, one command for each line, '#' starts a comment line:
//   wait <frames> | press <button>[+<button>...] [frames] | hold <button>[+<button>...] <frames>
//   stick <left|right> <x> <y> <frames>   (x and y are -100 to 100, y 100 is up)
//   mark <text>   (logs "Script: <text> at frame N")  | end   (real pad input works again)
//   Buttons: up down left right cross circle square triangle l1 r1 l2 r2 l3 r3 start select
//   The launcher reads host:input.script only if it starts from host:.
#include "Core/FixedString.h"
#include "Core/Types.h"

#include <string_view>

namespace Platform
{
    // Set this to false to remove the script from a release build. The launcher then does not read the file.
    inline constexpr bool INPUT_SCRIPT_ENABLED = true;

    inline constexpr usize MAX_SCRIPT_BYTES = 4096;
    inline constexpr usize MAX_SCRIPT_COMMANDS = 128;
    inline constexpr u32 MAX_SCRIPT_FRAMES = 36000;
    inline constexpr usize MAX_SCRIPT_ERRORS = 16;

    enum class ScriptKind : u8
    {
        WAIT,
        PRESS,
        HOLD,
        STICK,
        MARK,
        END,
    };

    struct ScriptCommand
    {
        ScriptKind Kind = ScriptKind::WAIT;
        bool IsRightStick = false;
        u16 Buttons = 0;
        u32 Frames = 0;

        // The stick position, -100 to 100.
        i8 X = 0;
        i8 Y = 0;

        Core::FixedString<48> Text;
    };

    struct Script
    {
        ScriptCommand Commands[MAX_SCRIPT_COMMANDS];
        usize Count = 0;

        // The line numbers, starting at 1, of the lines that were skipped. `ErrorCount` can be larger than
        // `MAX_SCRIPT_ERRORS`. The list then holds only the first lines.
        u32 ErrorLines[MAX_SCRIPT_ERRORS] = {};
        usize ErrorCount = 0;
    };

    // Reads `text` into `script`. A line that is not valid, or a line after the command limit, is skipped and
    // recorded in `ErrorLines`. Does not read more than `MAX_SCRIPT_BYTES` bytes.
    void ParseScript(std::string_view text, Script& script);
} // namespace Platform
