#include "Storage/IconSys.h"

#include "Storage/ShiftJis.h"

#include <cmath>
#include <cstring>

namespace Storage
{
    namespace
    {
        // Layout: magic 0, type 4, line break 6, unknown 8, transparency 12, background 16 (4 x 4 x i32), light
        // directions 80, light colours 128, ambient 176 (each 4 x f32), title 192 (68 bytes), list icon 260, copy
        // icon 324, delete icon 388 (each 64 bytes), unknown 452.
        constexpr usize MAGIC_AT = 0;
        constexpr usize LINE_BREAK_AT = 6;
        constexpr usize BACKGROUND_AT = 16;
        constexpr usize LIGHT_DIRECTION_AT = 80;
        constexpr usize LIGHT_COLOUR_AT = 128;
        constexpr usize AMBIENT_AT = 176;
        constexpr usize TITLE_AT = 192;
        constexpr usize TITLE_SIZE = 68;
        constexpr usize LIST_ICON_AT = 260;
        constexpr usize COPY_ICON_AT = 324;
        constexpr usize DELETE_ICON_AT = 388;
        constexpr usize FILE_NAME_SIZE = 64;
        constexpr usize MINIMUM_SIZE = DELETE_ICON_AT + FILE_NAME_SIZE;
        constexpr usize VECTOR_SIZE = 16;

        constexpr u8 MAGIC[4] = {'P', 'S', '2', 'D'};

        u32 ReadU32(const std::span<const u8> bytes, const usize at)
        {
            return static_cast<u32>(bytes[at]) | (static_cast<u32>(bytes[at + 1]) << 8) |
                   (static_cast<u32>(bytes[at + 2]) << 16) | (static_cast<u32>(bytes[at + 3]) << 24);
        }

        u16 ReadU16(const std::span<const u8> bytes, const usize at)
        {
            return static_cast<u16>(bytes[at] | (bytes[at + 1] << 8));
        }

        float ReadFloat(const std::span<const u8> bytes, const usize at, const float low, const float high)
        {
            const u32 bits = ReadU32(bytes, at);
            float value = 0.0f;
            std::memcpy(&value, &bits, sizeof(value));

            if (!std::isfinite(value)) return 0.0f;
            if (value < low) return low;

            return value > high ? high : value;
        }

        u8 ClampToByte(const u32 value)
        {
            // The file stores a signed 32-bit value. A negative value has the top bit set.
            if ((value & 0x80000000u) != 0) return 0;

            return value > 255 ? 255 : static_cast<u8>(value);
        }

        void ReadBackground(const std::span<const u8> bytes, IconSys& icon)
        {
            for (usize corner = 0; corner < 4; corner++)
            {
                for (usize channel = 0; channel < 4; channel++)
                {
                    const usize at = BACKGROUND_AT + corner * VECTOR_SIZE + channel * 4;
                    icon.Background[corner][channel] = ClampToByte(ReadU32(bytes, at));
                }
            }
        }

        void ReadLights(const std::span<const u8> bytes, IconSys& icon)
        {
            for (usize light = 0; light < 3; light++)
            {
                for (usize axis = 0; axis < 3; axis++)
                {
                    icon.LightDirection[light][axis] =
                        ReadFloat(bytes, LIGHT_DIRECTION_AT + light * VECTOR_SIZE + axis * 4, -1000.0f, 1000.0f);
                    icon.LightColour[light][axis] =
                        ReadFloat(bytes, LIGHT_COLOUR_AT + light * VECTOR_SIZE + axis * 4, 0.0f, 1.0f);
                }
            }

            for (usize channel = 0; channel < 3; channel++)
            {
                icon.Ambient[channel] = ReadFloat(bytes, AMBIENT_AT + channel * 4, 0.0f, 1.0f);
            }
        }

        usize LengthToZero(const std::span<const u8> bytes, const usize at, const usize size)
        {
            usize length = 0;
            while (length < size && bytes[at + length] != 0) length++;

            return length;
        }

        void ReadTitle(const std::span<const u8> bytes, IconSys& icon)
        {
            const std::span<const u8> title = bytes.subspan(TITLE_AT, LengthToZero(bytes, TITLE_AT, TITLE_SIZE));
            const usize lineBreak = ReadU16(bytes, LINE_BREAK_AT);

            icon.Title.Clear();
            icon.HasLineBreak = false;
            icon.LineBreak = 0;

            usize at = 0;
            while (at < title.size())
            {
                if (!icon.HasLineBreak && lineBreak != 0 && at >= lineBreak)
                {
                    icon.HasLineBreak = true;
                    icon.LineBreak = static_cast<u32>(icon.Title.Size());
                }

                usize used = 1;
                const u32 codePoint = DecodeShiftJis(title.subspan(at), used);
                char encoded[4];
                icon.Title.Append(std::string_view(encoded, EncodeUtf8(codePoint, encoded)));
                at += used;
            }

            if (icon.LineBreak == 0 || icon.LineBreak >= icon.Title.Size()) icon.HasLineBreak = false;
        }

        // Returns the code point at the start of `text`. `used` is the number of bytes. The text comes from
        // `EncodeUtf8`, thus a byte sequence that is not valid gives U+FFFD.
        u32 DecodeUtf8(const std::string_view text, usize& used)
        {
            const u8 first = static_cast<u8>(text[0]);
            const usize length = first < 0x80 ? 1 : (first >> 5) == 0x6 ? 2 : (first >> 4) == 0xE ? 3 : 4;

            used = 1;
            if (first < 0x80) return first;
            if (first < 0xC0 || length > text.size()) return REPLACEMENT_CHARACTER;

            u32 codePoint = first & (0xFFu >> (length + 1));
            for (usize i = 1; i < length; i++)
            {
                codePoint = (codePoint << 6) | (static_cast<u8>(text[i]) & 0x3Fu);
            }

            used = length;
            return codePoint;
        }

        // The ASCII character that the font can draw for a code point, or '?'. The full-width letters, digits and
        // symbols, the ideographic space, and the punctuation of JIS row 1 that has an ASCII equivalent are mapped.
        char AsciiOfCodePoint(const u32 codePoint)
        {
            if (codePoint >= 0x20 && codePoint < 0x7F) return static_cast<char>(codePoint);
            if (codePoint >= 0xFF01 && codePoint <= 0xFF5E) return static_cast<char>(codePoint - 0xFEE0);

            switch (codePoint)
            {
                case 0x3000: return ' ';
                case 0x3001: return ',';
                case 0x3002: return '.';
                case 0x30FB: return '.';
                case 0x2026: return '.';
                case 0x30FC: return '-';
                case 0x2010:
                case 0x2011:
                case 0x2012:
                case 0x2013:
                case 0x2014:
                case 0x2015:
                case 0x2212: return '-';
                case 0x2018:
                case 0x2019: return '\'';
                case 0x201C:
                case 0x201D: return '"';
                case 0x00D7: return 'x';
                case 0x00F7: return '/';
                case 0x3008: return '<';
                case 0x3009: return '>';
                case 0x300C: return '[';
                case 0x300D: return ']';
                case 0x301C: return '~';
                default: return '?';
            }
        }

        bool IsLowerLetter(const u32 codePoint)
        {
            const char ascii = AsciiOfCodePoint(codePoint);
            return ascii >= 'a' && ascii <= 'z';
        }

        u32 LastCodePointOf(const std::string_view text)
        {
            usize start = text.size() - 1;
            while (start > 0 && (static_cast<u8>(text[start]) & 0xC0u) == 0x80u) start--;

            usize used = 1;
            return DecodeUtf8(text.substr(start), used);
        }

        // Some cards have a line break inside a word, and a space there would split the word. The break is inside a
        // word if it has a lowercase letter on each side.
        bool NeedsSpaceAtBreak(const std::string_view first, const std::string_view second)
        {
            usize used = 1;
            const u32 before = LastCodePointOf(first);
            const u32 after = DecodeUtf8(second, used);

            if (AsciiOfCodePoint(before) == ' ' || AsciiOfCodePoint(after) == ' ') return false;

            return !(IsLowerLetter(before) && IsLowerLetter(after));
        }

        bool IsNameCharacter(const u8 byte)
        {
            return byte >= 0x20 && byte < 0x7F && byte != '/' && byte != '\\' && byte != ':';
        }

        template <usize CAPACITY>
        void ReadFileName(const std::span<const u8> bytes, const usize at, Core::FixedString<CAPACITY>& name)
        {
            const usize length = LengthToZero(bytes, at, FILE_NAME_SIZE);
            name.Clear();

            for (usize i = 0; i < length; i++)
            {
                if (!IsNameCharacter(bytes[at + i]))
                {
                    name.Clear();
                    return;
                }
            }

            name.Assign(std::string_view(reinterpret_cast<const char*>(bytes.data() + at), length));

            if (name.View() == "." || name.View() == "..") name.Clear();
        }
    }

    IconSysResult ParseIconSys(const std::span<const u8> bytes, IconSys& icon)
    {
        if (bytes.size() < MINIMUM_SIZE) return IconSysResult::TOO_SHORT;
        if (std::memcmp(bytes.data() + MAGIC_AT, MAGIC, sizeof(MAGIC)) != 0) return IconSysResult::BAD_MAGIC;

        icon = IconSys();
        ReadTitle(bytes, icon);
        ReadBackground(bytes, icon);
        ReadLights(bytes, icon);
        ReadFileName(bytes, LIST_ICON_AT, icon.ListIcon);
        ReadFileName(bytes, COPY_ICON_AT, icon.CopyIcon);
        ReadFileName(bytes, DELETE_ICON_AT, icon.DeleteIcon);

        return IconSysResult::OK;
    }

    Core::FixedString<128> TitleAsOneLine(const IconSys& icon)
    {
        Core::FixedString<128> line;
        const std::string_view title = icon.Title.View();

        if (!icon.HasLineBreak) return Core::FixedString<128>(title);

        const std::string_view first = title.substr(0, icon.LineBreak);
        const std::string_view second = title.substr(icon.LineBreak);

        line.Append(first);
        if (NeedsSpaceAtBreak(first, second)) line.Append(" ");
        line.Append(second);
        return line;
    }

    Core::FixedString<128> TitleAsAscii(const IconSys& icon)
    {
        const Core::FixedString<128> line = TitleAsOneLine(icon);
        Core::FixedString<128> ascii;

        std::string_view rest = line.View();
        while (!rest.empty())
        {
            usize used = 1;
            const char character = AsciiOfCodePoint(DecodeUtf8(rest, used));

            ascii.Append(std::string_view(&character, 1));
            rest.remove_prefix(used);
        }

        const usize first = ascii.View().find_first_not_of(' ');
        const usize last = ascii.View().find_last_not_of(' ');
        if (first == std::string_view::npos) return Core::FixedString<128>();

        return Core::FixedString<128>(ascii.View().substr(first, last - first + 1));
    }
}
