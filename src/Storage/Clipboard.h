#pragma once

#include "Storage/ItemList.h"

namespace Storage
{
    enum class ClipboardMode : u8
    {
        COPY,
        MOVE,
    };

    // The frame thread owns the clipboard. It holds names, not files: nothing changes on a device until a paste.
    void SetClipboard(ClipboardMode mode, const ItemList& items);

    void ClearClipboard();

    [[nodiscard]] bool IsClipboardEmpty();

    [[nodiscard]] ClipboardMode ModeOfClipboard();

    [[nodiscard]] const ItemList& ItemsOnClipboard();
}
