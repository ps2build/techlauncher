#include "Ui/HexViewText.h"

namespace Ui
{
    namespace
    {
        constexpr char DIGITS[] = "0123456789ABCDEF";
    }

    Core::FixedString<12> HexOffsetText(const u32 offset)
    {
        char text[9];

        for (i32 i = 0; i < 8; i++)
        {
            text[i] = DIGITS[(offset >> ((7 - i) * 4)) & 0xF];
        }

        text[8] = 0;
        return Core::FixedString<12>(text);
    }

    Core::FixedString<16> HexGroupText(const std::span<const u8> bytes)
    {
        Core::FixedString<16> text;

        for (usize i = 0; i < bytes.size(); i++)
        {
            const char pair[3] = {DIGITS[bytes[i] >> 4], DIGITS[bytes[i] & 0xF], ' '};

            text.Append(std::string_view(pair, i + 1 < bytes.size() ? 3 : 2));
        }

        return text;
    }

    Core::FixedString<20> AsciiText(const std::span<const u8> bytes)
    {
        Core::FixedString<20> text;

        for (const u8 byte : bytes)
        {
            const char letter = byte >= ' ' && byte <= '~' ? static_cast<char>(byte) : '.';

            text.Append(std::string_view(&letter, 1));
        }

        return text;
    }
} // namespace Ui
