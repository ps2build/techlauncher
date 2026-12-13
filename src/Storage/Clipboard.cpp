#include "Storage/Clipboard.h"

namespace Storage
{
    namespace
    {
        ItemList items;
        ClipboardMode mode = ClipboardMode::COPY;
    }

    void SetClipboard(const ClipboardMode newMode, const ItemList& newItems)
    {
        mode = newMode;
        items = newItems;
    }

    void ClearClipboard()
    {
        items.Count = 0;
    }

    bool IsClipboardEmpty()
    {
        return items.Count == 0;
    }

    ClipboardMode ModeOfClipboard()
    {
        return mode;
    }

    const ItemList& ItemsOnClipboard()
    {
        return items;
    }
}
