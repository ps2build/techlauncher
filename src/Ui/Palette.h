#pragma once

#include "Gs/DrawList.h"
#include "Storage/Settings.h"

namespace Ui
{
    // An alpha value from 0 to 1 as a GS alpha value. The value 0x80 is opaque.
    [[nodiscard]] constexpr u8 Alpha(const float opacity) { return static_cast<u8>(opacity * 128.0f + 0.5f); }

    // `color` with its alpha scaled by `opacity`, from 0 to 1.
    [[nodiscard]] constexpr Gs::Color Faded(const Gs::Color color, const float opacity)
    {
        return {color.R, color.G, color.B, static_cast<u8>(static_cast<float>(color.A) * opacity + 0.5f)};
    }

    [[nodiscard]] constexpr Gs::Color White(const float opacity) { return {0xFF, 0xFF, 0xFF, Alpha(opacity)}; }
    [[nodiscard]] constexpr Gs::Color Black(const float opacity) { return {0x00, 0x00, 0x00, Alpha(opacity)}; }

    // The colours of the program. Each name reads the colour of the colour set in use. `SelectColourSet` changes them.
    namespace Palette
    {
        struct Colours
        {
            Gs::Color GroundTop;
            Gs::Color GroundMiddle;
            Gs::Color GroundBottom;
            Gs::Color Metal;
            Gs::Color Focus;
            Gs::Color Text;
            Gs::Color Dim;

            // The text colour on a surface that has the focus colour.
            Gs::Color Ink;
            Gs::Color Glass;
            Gs::Color GlassLit;
            Gs::Color Line;

            // The light of the Home scene: the shafts, the horizon line and the dots. The alpha value is not used.
            Gs::Color Glow;
        };

        // Only `SelectColourSet` writes this value.
        extern Colours active;

        inline const Gs::Color& GROUND_TOP = active.GroundTop;
        inline const Gs::Color& GROUND_MIDDLE = active.GroundMiddle;
        inline const Gs::Color& GROUND_BOTTOM = active.GroundBottom;
        inline const Gs::Color& METAL = active.Metal;
        inline const Gs::Color& FOCUS = active.Focus;
        inline const Gs::Color& TEXT = active.Text;
        inline const Gs::Color& DIM = active.Dim;
        inline const Gs::Color& INK = active.Ink;
        inline const Gs::Color& GLASS = active.Glass;
        inline const Gs::Color& GLASS_LIT = active.GlassLit;
        inline const Gs::Color& LINE = active.Line;
        inline const Gs::Color& GLOW = active.Glow;

        // The colours of the app cubes. They are the same in each colour set.
        inline constexpr Gs::Color APP_COLOURS[] = {
            {0x5C, 0x6E, 0x80}, {0x3F, 0x6C, 0x8C}, {0x4A, 0x7A, 0x7A},
            {0x7A, 0x7F, 0x86}, {0x5F, 0x5C, 0x88}, {0x8A, 0x8F, 0x98},
        };
    }

    // Makes the colours of `set` the colours of the program. The baked chrome shows the new colours after
    // `ReloadBackdrop`.
    void SelectColourSet(Storage::ColourSet set);

    // The colour of the swatch of `set`.
    [[nodiscard]] Gs::Color SwatchOf(Storage::ColourSet set);
}
