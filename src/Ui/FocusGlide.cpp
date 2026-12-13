#include "Ui/FocusGlide.h"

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

        return {static_cast<i32>(std::lround(value[0])), static_cast<i32>(std::lround(value[1])),
                static_cast<i32>(std::lround(value[2])), static_cast<i32>(std::lround(value[3]))};
    }
}
