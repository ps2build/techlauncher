#pragma once

#include "Core/FixedString.h"
#include "Core/Types.h"

#include <span>

namespace Storage
{
    // The size of an icon.sys file that is complete.
    inline constexpr usize ICON_SYS_SIZE = 964;

    enum class IconSysResult : u8
    {
        OK,
        TOO_SHORT,
        BAD_MAGIC,
    };

    struct IconSys
    {
        // UTF-8. Both lines are in this string without a line break character.
        Core::FixedString<128> Title;

        // True if the title has two lines. The second line starts at `LineBreak` in `Title`.
        bool HasLineBreak = false;
        u32 LineBreak = 0;

        // Four corners, in the order of the file. Each value is 0 to 255, in the order red, green, blue, alpha.
        u8 Background[4][4] = {};

        // Three lights. Direction is x, y, z. Colour is red, green, blue, 0.0 to 1.0.
        float LightDirection[3][3] = {};
        float LightColour[3][3] = {};
        float Ambient[3] = {};

        // File names without a folder. A name that is not valid is empty.
        Core::FixedString<65> ListIcon;
        Core::FixedString<65> CopyIcon;
        Core::FixedString<65> DeleteIcon;
    };

    // Reads an icon.sys file. `icon` is not valid if the result is not OK. Every read is checked against the size of
    // `bytes`.
    [[nodiscard]] IconSysResult ParseIconSys(std::span<const u8> bytes, IconSys& icon);

    // The title as one line: the line break is a space.
    [[nodiscard]] Core::FixedString<128> TitleAsOneLine(const IconSys& icon);

    // The title as one line of ASCII for the font of the launcher, which has no other characters. A full-width ASCII
    // character and the common punctuation become their ASCII equivalent. Each other character becomes one '?'. The
    // spaces at both ends are removed.
    [[nodiscard]] Core::FixedString<128> TitleAsAscii(const IconSys& icon);
}
