#pragma once

#include "Gs/Texture.h"

namespace Ui
{
    struct Fonts
    {
        Gs::LoadedFont Small;
        Gs::LoadedFont Body;
        Gs::LoadedFont BodyStrong;
        Gs::LoadedFont Tab;
        Gs::LoadedFont TabStrong;
        Gs::LoadedFont Title;
        Gs::LoadedFont Badge;
        Gs::LoadedFont BadgeSmall;
        Gs::LoadedFont Detail;
        Gs::LoadedFont DetailStrong;
        Gs::LoadedFont Caption;
        Gs::LoadedFont Headline;
        Gs::LoadedFont Symbols;
        Gs::LoadedFont Icons;
    };

    [[nodiscard]] Fonts LoadFonts();
}
