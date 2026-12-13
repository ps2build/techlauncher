#include "Storage/ConfigText.h"

#include "Storage/FileName.h"

namespace Storage
{
    namespace
    {
        constexpr std::string_view PIN_KEY = "pin=";

        // `Text` is the body and the line end. The end is "\r\n", "\n", "\r" or empty for the last line.
        struct Line
        {
            std::string_view Text;
            std::string_view Body;
            std::string_view Ending;
        };

        bool NextLine(std::string_view& rest, Line& line)
        {
            if (rest.empty()) return false;

            const usize newline = rest.find('\n');
            const usize length = newline == std::string_view::npos ? rest.size() : newline + 1;

            line.Text = rest.substr(0, length);
            rest.remove_prefix(length);

            usize bodySize = line.Text.size();
            if (line.Text.ends_with('\n')) bodySize--;
            if (bodySize > 0 && line.Text[bodySize - 1] == '\r') bodySize--;

            line.Body = line.Text.substr(0, bodySize);
            line.Ending = line.Text.substr(bodySize);
            return true;
        }

        enum class LineKind : u8
        {
            OTHER,

            // A pin line that the list takes.
            PIN,

            // A pin line for a file that an earlier pin line already has.
            REPEAT,
        };

        bool IsUsablePath(const std::string_view value)
        {
            if (value.empty() || !HasDevicePrefix(value) || NameOf(value).empty()) return false;

            return !Path(value).IsCut();
        }

        bool IsListed(const PinFiles& pins, const std::string_view value)
        {
            for (usize i = 0; i < pins.Count; i++)
            {
                if (CompareNames(pins.Files[i].View(), value) == 0) return true;
            }

            return false;
        }

        // Adds the file to `taken` if the line is a pin line that the list takes. A pin line that the list cannot take
        // because it is full or because the path is not valid is `OTHER`.
        LineKind TakePin(const Line& line, PinFiles& taken)
        {
            if (!line.Body.starts_with(PIN_KEY)) return LineKind::OTHER;

            const std::string_view value = line.Body.substr(PIN_KEY.size());
            if (!IsUsablePath(value)) return LineKind::OTHER;
            if (IsListed(taken, value)) return LineKind::REPEAT;
            if (taken.Count == MAX_PINS) return LineKind::OTHER;

            taken.Files[taken.Count++].Assign(value);
            return LineKind::PIN;
        }

        // The line end of the first line. A text with no line end gets "\n".
        std::string_view EndingOf(const std::string_view text)
        {
            const usize newline = text.find('\n');
            if (newline == std::string_view::npos) return "\n";

            return newline > 0 && text[newline - 1] == '\r' ? "\r\n" : "\n";
        }

        void EndLastLine(ConfigText& text, const std::string_view ending)
        {
            const std::string_view written = text.View();
            if (written.empty() || written.ends_with('\n') || written.ends_with('\r')) return;

            text.Append(ending);
        }

        void AppendPinLine(ConfigText& text, const Path& file, const std::string_view ending)
        {
            text.Append(PIN_KEY);
            text.Append(file.View());
            text.Append(ending);
        }

        // Keeps the line as it is if it already shows the file.
        void ReplacePinLine(ConfigText& text, const Line& line, const Path& file)
        {
            if (line.Body.substr(PIN_KEY.size()) == file.View())
            {
                text.Append(line.Text);
                return;
            }

            AppendPinLine(text, file, line.Ending);
        }
    }

    void ParseConfigPins(const std::string_view text, PinFiles& pins)
    {
        std::string_view rest = text;
        Line line;

        pins.Count = 0;

        while (NextLine(rest, line))
        {
            TakePin(line, pins);
        }
    }

    bool BuildConfigText(const std::string_view original, const PinFiles& pins, ConfigText& text)
    {
        const std::string_view ending = EndingOf(original);
        PinFiles taken;
        usize next = 0;
        std::string_view rest = original;
        Line line;

        text.Clear();

        while (NextLine(rest, line))
        {
            const LineKind kind = TakePin(line, taken);

            if (kind == LineKind::OTHER) text.Append(line.Text);
            if (kind == LineKind::PIN && next < pins.Count) ReplacePinLine(text, line, pins.Files[next++]);
        }

        for (; next < pins.Count; next++)
        {
            EndLastLine(text, ending);
            AppendPinLine(text, pins.Files[next], ending);
        }

        return !text.IsCut();
    }
}
