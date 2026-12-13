#include "Ui/ClockLabel.h"

#include "Ui/Widgets.h"

namespace Ui
{
    namespace
    {
        constexpr usize DIGIT_COUNT = 10;

        i32 WidestDigit(const Gs::Font& font)
        {
            i32 widest = 0;
            for (usize i = 0; i < DIGIT_COUNT; i++)
            {
                const i32 advance = font.GlyphFor(static_cast<char>('0' + i)).Advance;
                if (advance > widest) widest = advance;
            }

            return widest;
        }

        // Draws the digit in the middle of a cell. Returns the width of the cell.
        i32 DrawDigit(Gs::DrawList& list, const Gs::LoadedFont& font, const i32 x, const i32 centreY, const i32 cell,
                      const u32 digit, const Gs::Color color)
        {
            const char character = static_cast<char>('0' + digit);
            const i32 advance = font.Data->GlyphFor(character).Advance;

            DrawTextMiddle(list, font, x + (cell - advance) / 2, centreY, std::string_view(&character, 1), color);
            return cell;
        }
    }

    void DrawClockLabel(Gs::DrawList& list, const Gs::LoadedFont& font, const i32 right, const i32 centreY,
                        const Platform::TimeOfDay& time, const Gs::Color color)
    {
        if (!time.IsValid) return;

        const i32 cell = WidestDigit(*font.Data);
        const i32 colon = Gs::MeasureText(*font.Data, ":");
        i32 x = right - (cell * 4 + colon);

        x += DrawDigit(list, font, x, centreY, cell, time.Hour / 10u, color);
        x += DrawDigit(list, font, x, centreY, cell, time.Hour % 10u, color);
        x += DrawTextMiddle(list, font, x, centreY, ":", color);
        x += DrawDigit(list, font, x, centreY, cell, time.Minute / 10u, color);
        DrawDigit(list, font, x, centreY, cell, time.Minute % 10u, color);
    }
}
