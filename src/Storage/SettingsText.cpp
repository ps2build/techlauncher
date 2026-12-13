#include "Storage/SettingsText.h"

#include <array>
#include <cstdio>
#include <span>

namespace Storage
{
    namespace
    {
        constexpr std::string_view COLOUR_NAMES[] = {"steel", "ice", "gunmetal", "cobalt"};
        constexpr std::string_view MOTION_NAMES[] = {"full", "reduced"};
        constexpr std::string_view CONFIRM_NAMES[] = {"region", "swapped"};
        constexpr std::string_view ICON_ANIMATION_NAMES[] = {"on", "off"};
        constexpr std::string_view SORT_NAMES[] = {"name", "changed", "size", "title"};

        // The names come from the mode table, thus the order of the values is the order of the modes.
        constexpr std::array<std::string_view, Gs::VIDEO_MODE_COUNT> VideoNames()
        {
            std::array<std::string_view, Gs::VIDEO_MODE_COUNT> names = {};

            for (usize i = 0; i < Gs::VIDEO_MODE_COUNT; i++)
            {
                names[i] = Gs::VIDEO_MODES[i].Name;
            }

            return names;
        }

        constexpr std::array<std::string_view, Gs::VIDEO_MODE_COUNT> VIDEO_NAMES = VideoNames();

        static_assert(std::size(COLOUR_NAMES) == static_cast<usize>(ColourSet::COUNT));
        static_assert(std::size(MOTION_NAMES) == static_cast<usize>(MotionMode::COUNT));
        static_assert(std::size(CONFIRM_NAMES) == static_cast<usize>(ConfirmMode::COUNT));
        static_assert(std::size(ICON_ANIMATION_NAMES) == static_cast<usize>(IconAnimationMode::COUNT));
        static_assert(std::size(SORT_NAMES) == static_cast<usize>(SortMode::COUNT));
        static_assert(std::size(VIDEO_NAMES) == static_cast<usize>(Gs::VideoModeId::COUNT));

        // The value of a key is the index of its name.
        struct Key
        {
            std::string_view Prefix;
            std::span<const std::string_view> Names;
        };

        constexpr Key KEYS[] = {
            {"colours=", COLOUR_NAMES},
            {"motion=", MOTION_NAMES},
            {"confirm=", CONFIRM_NAMES},
            {"video=", VIDEO_NAMES},
            {"iconanimation=", ICON_ANIMATION_NAMES},
            {"sort=", SORT_NAMES},
        };

        constexpr usize KEY_COUNT = std::size(KEYS);

        using Values = std::array<u8, KEY_COUNT>;

        Values ValuesOf(const Settings& settings)
        {
            return {static_cast<u8>(settings.Colours), static_cast<u8>(settings.Motion),
                    static_cast<u8>(settings.Confirm), static_cast<u8>(settings.Video),
                    static_cast<u8>(settings.IconAnimation), static_cast<u8>(settings.FilesSort)};
        }

        Settings SettingsOf(const Values& values)
        {
            return {static_cast<ColourSet>(values[0]), static_cast<MotionMode>(values[1]),
                    static_cast<ConfirmMode>(values[2]), static_cast<Gs::VideoModeId>(values[3]),
                    static_cast<IconAnimationMode>(values[4]), static_cast<SortMode>(values[5]), {}};
        }

        constexpr std::string_view POSITION_PREFIX = "position=";

        using PositionText = Core::FixedString<16>;

        PositionText TextOfPosition(const PicturePosition& position)
        {
            char buffer[16];

            std::snprintf(buffer, sizeof(buffer), "%d,%d", static_cast<int>(position.X), static_cast<int>(position.Y));
            return PositionText(buffer);
        }

        // Takes an optional minus sign and one to three digits.
        bool TakeNumber(std::string_view& text, i32& value)
        {
            const bool isNegative = text.starts_with('-');
            usize used = isNegative ? 1 : 0;
            i32 number = 0;
            usize digits = 0;

            while (used < text.size() && text[used] >= '0' && text[used] <= '9' && digits < 3)
            {
                number = number * 10 + (text[used] - '0');
                used++;
                digits++;
            }

            if (digits == 0) return false;

            text.remove_prefix(used);
            value = isNegative ? -number : number;
            return true;
        }

        bool IsInRange(const i32 value)
        {
            return value >= -Gs::PICTURE_STEPS_LIMIT && value <= Gs::PICTURE_STEPS_LIMIT;
        }

        // A value that is not valid gives the default position.
        PicturePosition ParsePosition(std::string_view text)
        {
            PicturePosition position;

            if (!TakeNumber(text, position.X) || !text.starts_with(',')) return {};

            text.remove_prefix(1);
            if (!TakeNumber(text, position.Y) || !text.empty()) return {};
            if (!IsInRange(position.X) || !IsInRange(position.Y)) return {};

            return position;
        }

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

        // Returns KEY_COUNT if the line is not a setting line.
        usize KeyOf(const Line& line)
        {
            for (usize i = 0; i < KEY_COUNT; i++)
            {
                if (line.Body.starts_with(KEYS[i].Prefix)) return i;
            }

            return KEY_COUNT;
        }

        // Returns the default value 0 for a name that is not known.
        u8 ValueOf(const Key& key, const std::string_view name)
        {
            for (usize i = 0; i < key.Names.size(); i++)
            {
                if (key.Names[i] == name) return static_cast<u8>(i);
            }

            return 0;
        }

        bool IsPositionLine(const Line& line)
        {
            return line.Body.starts_with(POSITION_PREFIX);
        }

        void AppendPositionLine(ConfigText& text, const PicturePosition& position, const std::string_view ending)
        {
            text.Append(POSITION_PREFIX);
            text.Append(TextOfPosition(position).View());
            text.Append(ending);
        }

        // Keeps the line as it is if it already shows the position.
        void ReplacePositionLine(ConfigText& text, const Line& line, const PicturePosition& position)
        {
            if (line.Body.substr(POSITION_PREFIX.size()) == TextOfPosition(position).View())
            {
                text.Append(line.Text);
                return;
            }

            AppendPositionLine(text, position, line.Ending);
        }

        void AppendSettingLine(ConfigText& text, const usize key, const u8 value, const std::string_view ending)
        {
            text.Append(KEYS[key].Prefix);
            text.Append(KEYS[key].Names[value]);
            text.Append(ending);
        }

        // Keeps the line as it is if it already shows the value.
        void ReplaceSettingLine(ConfigText& text, const Line& line, const usize key, const u8 value)
        {
            if (line.Body.substr(KEYS[key].Prefix.size()) == KEYS[key].Names[value])
            {
                text.Append(line.Text);
                return;
            }

            AppendSettingLine(text, key, value, line.Ending);
        }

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
    }

    Settings ParseConfigSettings(const std::string_view text)
    {
        Values values = {};
        PicturePosition position;
        bool isPositionSeen = false;
        std::array<bool, KEY_COUNT> isSeen = {};
        std::string_view rest = text;
        Line line;

        while (NextLine(rest, line))
        {
            if (IsPositionLine(line) && !isPositionSeen)
            {
                isPositionSeen = true;
                position = ParsePosition(line.Body.substr(POSITION_PREFIX.size()));
                continue;
            }

            const usize key = KeyOf(line);
            if (key == KEY_COUNT || isSeen[key]) continue;

            isSeen[key] = true;
            values[key] = ValueOf(KEYS[key], line.Body.substr(KEYS[key].Prefix.size()));
        }

        Settings settings = SettingsOf(values);

        settings.Position = position;
        return settings;
    }

    bool BuildSettingsText(const std::string_view original, const Settings& settings, ConfigText& text)
    {
        const Values values = ValuesOf(settings);
        const std::string_view ending = EndingOf(original);
        bool isPositionSeen = false;
        std::array<bool, KEY_COUNT> isSeen = {};
        std::string_view rest = original;
        Line line;

        text.Clear();

        while (NextLine(rest, line))
        {
            if (IsPositionLine(line))
            {
                if (!isPositionSeen) ReplacePositionLine(text, line, settings.Position);

                isPositionSeen = true;
                continue;
            }

            const usize key = KeyOf(line);

            if (key == KEY_COUNT)
            {
                text.Append(line.Text);
                continue;
            }

            if (isSeen[key]) continue;

            isSeen[key] = true;
            ReplaceSettingLine(text, line, key, values[key]);
        }

        for (usize key = 0; key < KEY_COUNT; key++)
        {
            if (isSeen[key] || values[key] == 0) continue;

            EndLastLine(text, ending);
            AppendSettingLine(text, key, values[key], ending);
        }

        if (!isPositionSeen && settings.Position != PicturePosition{})
        {
            EndLastLine(text, ending);
            AppendPositionLine(text, settings.Position, ending);
        }

        return !text.IsCut();
    }
}
