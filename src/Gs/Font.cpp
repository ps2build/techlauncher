#include "Gs/Font.h"

namespace Gs
{
    const Glyph& Font::GlyphFor(const char character) const
    {
        const u32 index = static_cast<u8>(character) - FIRST_CHARACTER;
        if (index >= GLYPH_COUNT) return Glyphs['?' - FIRST_CHARACTER];

        return Glyphs[index];
    }

    i32 MeasureText(const Font& font, const std::string_view text)
    {
        i32 width = 0;
        for (const char character : text)
        {
            width += font.GlyphFor(character).Advance;
        }

        return width;
    }
}
