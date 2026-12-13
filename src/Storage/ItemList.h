#pragma once

#include "Core/FixedString.h"
#include "Storage/Directory.h"
#include "Storage/Path.h"

#include <string_view>

namespace Storage
{
    inline constexpr usize MAX_ITEMS = MAX_ENTRIES;

    // Items of one folder, by name. The names are the names that the listing of the folder has.
    struct ItemList
    {
        Path Folder;
        Core::FixedString<128> Names[MAX_ITEMS];
        usize Count = 0;
    };

    // Returns false if the list is full or if the name does not fit.
    bool AddItem(ItemList& items, std::string_view name);

    // Empties the list and sets its folder.
    void ResetItems(ItemList& items, std::string_view folder);
}
