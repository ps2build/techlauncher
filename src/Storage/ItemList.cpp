#include "Storage/ItemList.h"

namespace Storage
{
    bool AddItem(ItemList& items, const std::string_view name)
    {
        if (items.Count == MAX_ITEMS) return false;

        Core::FixedString<128>& slot = items.Names[items.Count];

        slot.Assign(name);
        if (slot.IsCut()) return false;

        items.Count++;
        return true;
    }

    void ResetItems(ItemList& items, const std::string_view folder)
    {
        items.Folder.Assign(folder);
        items.Count = 0;
    }
}
