#include "Ui/Fonts.h"

#include "Assets/Fonts.h"

namespace Ui
{
    Fonts LoadFonts()
    {
        Fonts fonts;
        fonts.Small = Gs::LoadFont(Assets::SMALL_FONT);
        fonts.Body = Gs::LoadFont(Assets::BODY_FONT);
        fonts.BodyStrong = Gs::LoadFont(Assets::BODY_STRONG_FONT);
        fonts.Tab = Gs::LoadFont(Assets::TAB_FONT);
        fonts.TabStrong = Gs::LoadFont(Assets::TAB_STRONG_FONT);
        fonts.Title = Gs::LoadFont(Assets::TITLE_FONT);
        fonts.Badge = Gs::LoadFont(Assets::BADGE_FONT);
        fonts.BadgeSmall = Gs::LoadFont(Assets::BADGE_SMALL_FONT);
        fonts.Detail = Gs::LoadFont(Assets::DETAIL_FONT);
        fonts.DetailStrong = Gs::LoadFont(Assets::DETAIL_STRONG_FONT);
        fonts.Caption = Gs::LoadFont(Assets::CAPTION_FONT);
        fonts.Headline = Gs::LoadFont(Assets::HEADLINE_FONT);
        fonts.Symbols = Gs::LoadFont(Assets::SYMBOL_FONT);
        fonts.Icons = Gs::LoadFont(Assets::ICON_FONT);

        return fonts;
    }
}
