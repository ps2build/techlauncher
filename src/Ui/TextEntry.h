#pragma once

#include "Core/EditBuffer.h"
#include "Core/FixedString.h"
#include "Gs/DrawList.h"
#include "Motion/Tween.h"
#include "Platform/Pad.h"
#include "Ui/ButtonStrip.h"
#include "Ui/FocusGlide.h"
#include "Ui/Fonts.h"
#include "Ui/KeyGrid.h"

#include <string_view>

namespace Ui
{
    enum class EntryResult : u8
    {
        NONE,

        // The user chose Done or pressed Start or R2, and `Check` had no complaint. The text is in `TextEntry::Text`.
        ACCEPTED,

        // The user pressed Circle.
        CANCELLED,
    };

    inline constexpr usize MAX_ENTRY_TEXT = 128;

    // A grid of keys over the dimmed content area. The user moves over the keys and types one character with Cross. The
    // text has a cursor and a length limit that the counter shows.
    struct TextEntry
    {
        bool IsOpen = false;

        Motion::Tween<1> Rise;
        Core::FixedString<24> Title;
        Core::EditBuffer<MAX_ENTRY_TEXT> Text;
        KeyPage Page = KeyPage::LOWER;

        // The key that has the focus. Row 4 is the row of function keys.
        i32 Row = 0;
        i32 Column = 0;

        // The pane of the focused key. It glides from key to key.
        FocusGlide Glide;

        // Returns false for a character that the text cannot have. It can be null.
        bool (*Accepts)(char) = nullptr;

        // Returns null if the text can be accepted, or a short label that tells why not. It can be null. The label
        // must stay valid until the next call.
        const char* (*Check)(std::string_view text) = nullptr;
    };

    // Opens the entry with `initial` and the cursor at its end. `limit` is the most characters, up to `MAX_ENTRY_TEXT`.
    void OpenEntry(TextEntry& entry, std::string_view title, std::string_view initial, usize limit,
                   bool (*accepts)(char), const char* (*check)(std::string_view text));

    // Takes all input while the entry is open. The entry closes when it returns a result.
    [[nodiscard]] EntryResult UpdateEntry(TextEntry& entry, Platform::PadState pad);

    void DrawEntry(Gs::DrawList& list, const TextEntry& entry, const Fonts& fonts);

    // The hints of the button strip while the entry is open.
    [[nodiscard]] Strip EntryStrip();
}
