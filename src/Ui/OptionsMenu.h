#pragma once

#include "Core/FixedString.h"
#include "Gs/DrawList.h"
#include "Motion/Timeline.h"
#include "Motion/Tween.h"
#include "Platform/Pad.h"
#include "Ui/ButtonStrip.h"
#include "Ui/FocusGlide.h"
#include "Ui/Fonts.h"

#include <span>
#include <string_view>

namespace Ui
{
    enum class MenuAction : u8
    {
        NONE,
        PIN_TO_HOME,
        UNPIN_FROM_HOME,
        COPY,
        MOVE,
        PASTE_HERE,
        DELETE_ITEMS,
        RENAME,
        VIEW_AS_HEX,
        NEW_FOLDER,
        VALUE_PREVIOUS,
        VALUE_NEXT,
    };

    struct MenuRow
    {
        MenuAction Action = MenuAction::NONE;

        // The text must stay valid while the menu is open.
        std::string_view Label;

        // The value that the row shows. A row with a value does not close the menu: Left returns
        // `MenuAction::VALUE_PREVIOUS`, and Right and Cross return `MenuAction::VALUE_NEXT`. The text must stay valid
        // while the menu is open.
        std::string_view Value = {};
    };

    inline constexpr usize MAX_MENU_ROWS = 10;

    // A panel at the right edge of the content area, below the top bar. The row that has the focus is a solid block.
    struct OptionsMenu
    {
        bool IsOpen = false;
        MenuRow Rows[MAX_MENU_ROWS];
        usize Count = 0;
        i32 Focus = 0;

        // A line of dim text above the rows. The panel has no header line if the text is empty.
        Core::FixedString<24> Header;

        // The time that the focused row has been the active item. The name marquee uses it.
        Motion::Timeline Active;

        Motion::Tween<1> Rise;

        FocusGlide Glide;
    };

    // Shows `header` above the rows of the open menu. Call it right after `OpenMenu`.
    void SetMenuHeader(OptionsMenu& menu, std::string_view header);

    // Opens the menu with the first row in focus. Does nothing if `rows` is empty. Extra rows are left out.
    void OpenMenu(OptionsMenu& menu, std::span<const MenuRow> rows);

    // Moves the focus. Cross closes the menu and returns the action of the row that has the focus, except on a row with
    // a value. Circle and Triangle close the menu and return `MenuAction::NONE`.
    [[nodiscard]] MenuAction UpdateMenu(OptionsMenu& menu, Platform::PadState pad);

    void DrawMenu(Gs::DrawList& list, const OptionsMenu& menu, const Fonts& fonts);

    // The hints of the button strip while a menu is open.
    [[nodiscard]] std::span<const Hint> MenuHints();
}
