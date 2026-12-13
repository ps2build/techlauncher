#include "Platform/InputScript.h"

#include "Platform/Pad.h"

#include <array>

namespace Platform
{
    namespace
    {
        struct ButtonName
        {
            std::string_view Name;
            Button Value;
        };

        constexpr std::array BUTTON_NAMES = {
            ButtonName{"up", Button::UP},         ButtonName{"down", Button::DOWN},
            ButtonName{"left", Button::LEFT},     ButtonName{"right", Button::RIGHT},
            ButtonName{"cross", Button::CROSS},   ButtonName{"circle", Button::CIRCLE},
            ButtonName{"square", Button::SQUARE}, ButtonName{"triangle", Button::TRIANGLE},
            ButtonName{"l1", Button::L1},         ButtonName{"r1", Button::R1},
            ButtonName{"l2", Button::L2},         ButtonName{"r2", Button::R2},
            ButtonName{"l3", Button::L3},         ButtonName{"r3", Button::R3},
            ButtonName{"start", Button::START},   ButtonName{"select", Button::SELECT},
        };

        bool IsBlank(const char c)
        {
            return c == ' ' || c == '\t' || c == '\r';
        }

        std::string_view Trim(std::string_view text)
        {
            while (!text.empty() && IsBlank(text.front()))
                text.remove_prefix(1);
            while (!text.empty() && IsBlank(text.back()))
                text.remove_suffix(1);

            return text;
        }

        // Takes the first word from `text`.
        std::string_view TakeWord(std::string_view& text)
        {
            text = Trim(text);
            usize size = 0;
            while (size < text.size() && !IsBlank(text[size]))
                size++;

            const std::string_view word = text.substr(0, size);
            text.remove_prefix(size);
            return word;
        }

        bool ParseNumber(const std::string_view word, const i32 low, const i32 high, i32& value)
        {
            usize index = word.starts_with('-') ? 1 : 0;
            if (index == word.size() || word.size() - index > 6) return false;

            i32 number = 0;
            for (; index < word.size(); index++)
            {
                if (word[index] < '0' || word[index] > '9') return false;

                number = number * 10 + (word[index] - '0');
            }

            value = word.front() == '-' ? -number : number;
            return value >= low && value <= high;
        }

        bool ParseFrames(const std::string_view word, u32& frames)
        {
            i32 value = 0;
            if (!ParseNumber(word, 1, static_cast<i32>(MAX_SCRIPT_FRAMES), value)) return false;

            frames = static_cast<u32>(value);
            return true;
        }

        bool ParseButtons(std::string_view word, u16& buttons)
        {
            buttons = 0;

            for (;;)
            {
                const usize plus = word.find('+');
                const std::string_view name = word.substr(0, plus);
                bool isFound = false;

                for (const ButtonName& entry : BUTTON_NAMES)
                {
                    if (entry.Name != name) continue;

                    buttons = static_cast<u16>(buttons | static_cast<u16>(entry.Value));
                    isFound = true;
                }

                if (!isFound) return false;
                if (plus == std::string_view::npos) return true;

                word.remove_prefix(plus + 1);
            }
        }

        bool ParseWait(std::string_view rest, ScriptCommand& command)
        {
            command.Kind = ScriptKind::WAIT;

            return ParseFrames(TakeWord(rest), command.Frames) && Trim(rest).empty();
        }

        bool ParsePress(std::string_view rest, ScriptCommand& command)
        {
            command.Kind = ScriptKind::PRESS;
            command.Frames = 2;
            if (!ParseButtons(TakeWord(rest), command.Buttons)) return false;

            const std::string_view frames = TakeWord(rest);
            if (!frames.empty() && !ParseFrames(frames, command.Frames)) return false;

            return Trim(rest).empty();
        }

        bool ParseHold(std::string_view rest, ScriptCommand& command)
        {
            command.Kind = ScriptKind::HOLD;
            if (!ParseButtons(TakeWord(rest), command.Buttons)) return false;

            return ParseFrames(TakeWord(rest), command.Frames) && Trim(rest).empty();
        }

        bool ParseStick(std::string_view rest, ScriptCommand& command)
        {
            command.Kind = ScriptKind::STICK;

            const std::string_view side = TakeWord(rest);
            if (side != "left" && side != "right") return false;

            command.IsRightStick = side == "right";

            i32 x = 0;
            i32 y = 0;
            if (!ParseNumber(TakeWord(rest), -100, 100, x) || !ParseNumber(TakeWord(rest), -100, 100, y)) return false;

            command.X = static_cast<i8>(x);
            command.Y = static_cast<i8>(y);
            return ParseFrames(TakeWord(rest), command.Frames) && Trim(rest).empty();
        }

        bool ParseMark(const std::string_view rest, ScriptCommand& command)
        {
            command.Kind = ScriptKind::MARK;
            command.Text.Assign(Trim(rest));

            return !command.Text.IsEmpty();
        }

        bool ParseLine(std::string_view line, ScriptCommand& command)
        {
            const std::string_view verb = TakeWord(line);

            if (verb == "mark") return ParseMark(line, command);

            const usize comment = line.find('#');
            if (comment != std::string_view::npos) line = line.substr(0, comment);

            if (verb == "wait") return ParseWait(line, command);
            if (verb == "press") return ParsePress(line, command);
            if (verb == "hold") return ParseHold(line, command);
            if (verb == "stick") return ParseStick(line, command);
            if (verb == "end")
            {
                command.Kind = ScriptKind::END;
                return Trim(line).empty();
            }

            return false;
        }

        void RecordError(Script& script, const u32 lineNumber)
        {
            if (script.ErrorCount < MAX_SCRIPT_ERRORS) script.ErrorLines[script.ErrorCount] = lineNumber;

            script.ErrorCount++;
        }

        void ParseOneLine(const std::string_view line, const u32 lineNumber, Script& script)
        {
            const std::string_view text = Trim(line);
            if (text.empty() || text.front() == '#') return;

            ScriptCommand command;
            if (script.Count == MAX_SCRIPT_COMMANDS || !ParseLine(text, command))
            {
                RecordError(script, lineNumber);
                return;
            }

            script.Commands[script.Count] = command;
            script.Count++;
        }
    } // namespace

    void ParseScript(std::string_view text, Script& script)
    {
        script.Count = 0;
        script.ErrorCount = 0;
        if (text.size() > MAX_SCRIPT_BYTES) text = text.substr(0, MAX_SCRIPT_BYTES);

        u32 lineNumber = 1;
        while (!text.empty())
        {
            const usize newline = text.find('\n');
            ParseOneLine(text.substr(0, newline), lineNumber, script);
            lineNumber++;

            if (newline == std::string_view::npos) break;

            text.remove_prefix(newline + 1);
        }
    }
} // namespace Platform
