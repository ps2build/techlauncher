#pragma once

#include "Core/FixedString.h"
#include "Storage/ItemList.h"

#include <string_view>

namespace Ui
{
    using ConfirmText = Core::FixedString<512>;

    // The names of the first three items, for example "a, b, c and 2 more", "a and b" or "a".
    void AppendItemNames(ConfirmText& text, const Storage::ItemList& items);

    // "<names> will be removed from <device>. This cannot be undone."
    [[nodiscard]] ConfirmText DeleteBody(const Storage::ItemList& items, std::string_view device);

    // "<names> will replace the items with the same names on <device>."
    [[nodiscard]] ConfirmText ReplaceBody(const Storage::ItemList& items, std::string_view device);
}
