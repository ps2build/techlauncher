#pragma once

#include "Core/Types.h"

#include <string_view>

namespace Gs
{
    struct Glyph
    {
        u16 X;
        u16 Y;
        u8 Width;
        u8 Height;

        // The distance from the pen position and the top of the line to the top-left of the glyph.
        i8 OffsetX;
        i8 OffsetY;

        u8 Advance;
    };

    // A glyph atlas for the characters 32 to 126. A character outside this range draws as '?'.
    struct Font
    {
        static constexpr u32 FIRST_CHARACTER = 32;
        static constexpr u32 GLYPH_COUNT = 95;

        u16 AtlasWidth;
        u16 AtlasHeight;
        u8 LineHeight;
        u8 Ascent;
        const Glyph* Glyphs;

        // 4 bits for each pixel. The low 4 bits of a byte are the left pixel.
        const u8* Pixels;

        [[nodiscard]] const Glyph& GlyphFor(char character) const;
    };

    [[nodiscard]] i32 MeasureText(const Font& font, std::string_view text);
}
