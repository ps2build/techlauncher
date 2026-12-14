#include "Ui/FocusGlide.h"

#include "Core/Round.h"

#include <cmath>

namespace Ui
{
    namespace
    {
        Motion::Values<4> ValuesOf(const Gs::Rect rect)
        {
            return {static_cast<float>(rect.X), static_cast<float>(rect.Y), static_cast<float>(rect.Width),
                    static_cast<float>(rect.Height)};
        }
    }

    void MoveFocusPane(FocusGlide& glide, const Gs::Rect target)
    {
        if (!glide.IsPlaced)
        {
            ReplaceFocusPane(glide, target);
            return;
        }

        Motion::Start(glide.Rect, Motion::Token::FOCUS_GLIDE, ValuesOf(target));
    }

    void ReplaceFocusPane(FocusGlide& glide, const Gs::Rect target)
    {
        Motion::Settle(glide.Rect, ValuesOf(target));
        glide.IsPlaced = true;
    }

    Gs::Rect PaneOf(const FocusGlide& glide)
    {
        const Motion::Values<4> value = Motion::ValueOf(glide.Rect);

        return {Core::RoundToInt(value[0]), Core::RoundToInt(value[1]),
                Core::RoundToInt(value[2]), Core::RoundToInt(value[3])};
    }
}
