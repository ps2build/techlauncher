#pragma once

#include "Gs/DrawList.h"
#include "Ui/Fonts.h"

#include <span>
#include <string_view>

namespace Ui
{
    struct Hint
    {
        // A character of the symbol font: 'X' cross, 'T' triangle, 'S' square, 'O' circle.
        std::string_view Symbol;
        std::string_view Label;
    };

    // A hint with button names in thin frames instead of a symbol. The names are in a row.
    struct BadgeHint
    {
        std::span<const std::string_view> Names;
        std::string_view Label;
    };

    // The hints of a screen. The START hint is last.
    struct Strip
    {
        std::span<const Hint> Hints;
        BadgeHint Badges;
        bool HasStart = true;

        // Drawn after `Badges`.
        std::span<const BadgeHint> MoreBadges = {};
    };

    // Draws the hints. If `activity` is not empty, it draws a turning square and the text at the right end. `frame` is
    // the frame counter of the program. `reservedRight` is the width at the right end that another element uses. The
    // hints that do not fit before it are not drawn, the last hints first.
    void DrawButtonStrip(Gs::DrawList& list, const Strip& strip, std::string_view activity, u32 frame, i32 reservedRight,
                         const Fonts& fonts);
}
