#pragma once

#include "Gs/DrawList.h"

#include <string_view>

// The drawing primitives that all screens share. A screen composes these and does not call `Gs::DrawList` for a
// shape that a primitive here can draw.
namespace Ui
{
    // Text. `centreY` is the middle of the text line. Each function returns the width of the drawn text.
    i32 DrawTextMiddle(Gs::DrawList& list, const Gs::LoadedFont& font, i32 x, i32 centreY, std::string_view text,
                       Gs::Color color);
    i32 DrawTextRight(Gs::DrawList& list, const Gs::LoadedFont& font, i32 right, i32 centreY, std::string_view text,
                      Gs::Color color);

    // Cuts the text and adds "..." if it is wider than `maxWidth`.
    i32 DrawTextFitted(Gs::DrawList& list, const Gs::LoadedFont& font, i32 x, i32 centreY, i32 maxWidth,
                       std::string_view text, Gs::Color color);

    // Like `DrawTextFitted`, with the text centred on `centreX`.
    i32 DrawTextFittedCentred(Gs::DrawList& list, const Gs::LoadedFont& font, i32 centreX, i32 centreY, i32 maxWidth,
                              std::string_view text, Gs::Color color);

    // The distance in pixels that the marquee text has moved left after `seconds` seconds. The result is 0 if the text fits.
    [[nodiscard]] i32 MarqueeOffset(float seconds, i32 textWidth, i32 maxWidth);

    // Draws like `DrawTextFitted` if the text fits. If not, the text scrolls inside `maxWidth`.
    // `seconds` is the time since the item became active.
    i32 DrawTextMarquee(Gs::DrawList& list, const Gs::LoadedFont& font, i32 x, i32 centreY, i32 maxWidth,
                        std::string_view text, Gs::Color color, float seconds);

    // Like `DrawTextMarquee`, with a text that fits centred on `centreX`. A text that does not fit starts at the left.
    i32 DrawTextMarqueeCentred(Gs::DrawList& list, const Gs::LoadedFont& font, i32 centreX, i32 centreY, i32 maxWidth,
                               std::string_view text, Gs::Color color, float seconds);

    // Surfaces.

    enum class Corners : u8
    {
        // The radius is 2 pixels.
        ROUND,
        SQUARE,
    };

    // A glass pane: the fill, then a highlight that fades out below the top edge. The frame of the pane is 1 pixel
    // thick and is not part of the pane. The highlight starts inside the frame, `highlightHeight` rows tall. The row
    // of the frame at the bottom shows the first row of the highlight, as the design boards do.
    void DrawGlass(Gs::DrawList& list, Gs::Rect rect, Gs::Color fill, float highlight, i32 highlightHeight,
                   Corners corners = Corners::ROUND);

    // A glass bar with a lit top edge: the fill, a light band at the top, a dark band at the bottom, a frame with a
    // bright top line and a thin light line below the top line.
    void DrawLitPane(Gs::DrawList& list, Gs::Rect rect);

    // A raised panel of metal: the metal fill, a light band at the top, a dark band at the bottom, and a frame with a
    // bright top line. The corners are round.
    void DrawMetalPanel(Gs::DrawList& list, Gs::Rect rect);

    // The soft shadow of a panel. The shadow has the shape of `rect`, 14 pixels to the left, with edges that fade
    // across 24 pixels on each side of the edge. Draw it before the panel. The panel must hide the middle.
    void DrawPanelShadow(Gs::DrawList& list, Gs::Rect rect);

    // A frame that is 1 pixel thick and made of dashes. The dashes of a side share its length in equal gaps.
    void DrawDashedFrame(Gs::DrawList& list, Gs::Rect rect, Gs::Color color);

    enum class RowLook : u8
    {
        PLAIN,

        // A very faint fill, for the tiles of a grid.
        FAINT,
        GLASS,

        // The current row of a pane that does not have the focus.
        SELECTED,
        FOCUSED,

        // A solid block in the focus colour, for the current row of a menu.
        SOLID,
    };

    // The background of one row in a list or a column.
    void DrawRowPane(Gs::DrawList& list, Gs::Rect rect, RowLook look);

    // A light band that crosses `pane` from left to right in 3.2 seconds and starts again. It stays inside the 1 pixel
    // frame of the pane. It stands still, out of the pane, if the Motion setting is Reduced.
    void DrawTitleSweep(Gs::DrawList& list, Gs::Rect pane);

    // Lines.

    inline constexpr i32 PATH_LINK_WIDTH = 16;
    inline constexpr i32 UNDERLINE_HEIGHT = 3;

    // The line between two steps of a path. `centreY` is the row of the line. Returns the width.
    i32 DrawPathLink(Gs::DrawList& list, i32 x, i32 centreY);

    // The line below the current section. `y` is the top of the line.
    void DrawUnderline(Gs::DrawList& list, i32 x, i32 y, i32 width);

    // Labels. Each function returns the width of the label.

    // The size of a badge. A key-cap in a list of controls is wider than its text and has more space above and below.
    struct BadgeShape
    {
        // The text is centred if the badge is wider than the text.
        i32 MinWidth = 0;
        i32 PaddingY = 1;
    };

    // The width that `DrawBadge` gives to the badge.
    [[nodiscard]] i32 MeasureBadge(const Gs::LoadedFont& font, std::string_view text, BadgeShape shape = {});

    // A button name in a thin frame.
    i32 DrawBadge(Gs::DrawList& list, const Gs::LoadedFont& font, i32 x, i32 centreY, std::string_view text,
                  Gs::Color color, BadgeShape shape = {});

    // One step of a path. The current step is a solid block in the focus colour.
    i32 DrawChip(Gs::DrawList& list, const Gs::LoadedFont& font, i32 x, i32 centreY, std::string_view text,
                 bool isCurrent);

    // Marks.

    inline constexpr i32 SPINNER_SIZE = 10;
    inline constexpr i32 SPINNER_SMALL_SIZE = 9;

    // A square outline that turns one full turn in 1.4 seconds. It stands still if the Motion setting is Reduced.
    // The turning square has its centre in a box of `size` pixels with its left edge at `x`. Returns the width.
    i32 DrawSpinner(Gs::DrawList& list, i32 x, i32 centreY, Gs::Color color, i32 size = SPINNER_SIZE);

    // A filled square shows a ready device. A dash shows an empty slot.
    void DrawStateGlyph(Gs::DrawList& list, i32 x, i32 centreY, bool isReady);

    // The box that shows if a list item is marked. The corners are square.
    void DrawMarkBox(Gs::DrawList& list, i32 x, i32 centreY, bool isMarked);
}
