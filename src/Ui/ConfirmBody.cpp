#include "Ui/ConfirmBody.h"

#include <cstdio>

namespace Ui
{
    namespace
    {
        constexpr usize NAMES_SHOWN = 3;

        void AppendCount(ConfirmText& text, const usize count)
        {
            char digits[16];
            std::snprintf(digits, sizeof(digits), "%u", static_cast<unsigned>(count));
            text.Append(digits);
        }
    }

    void AppendItemNames(ConfirmText& text, const Storage::ItemList& items)
    {
        const usize shown = items.Count < NAMES_SHOWN ? items.Count : NAMES_SHOWN;
        const usize hidden = items.Count - shown;

        for (usize i = 0; i < shown; i++)
        {
            const bool isLast = i + 1 == shown;

            if (i > 0) text.Append(isLast && hidden == 0 ? " and " : ", ");
            text.Append(items.Names[i].View());
        }

        if (hidden == 0) return;

        text.Append(" and ");
        AppendCount(text, hidden);
        text.Append(" more");
    }

    ConfirmText DeleteBody(const Storage::ItemList& items, const std::string_view device)
    {
        ConfirmText text;

        AppendItemNames(text, items);
        text.Append(" will be removed from ");
        text.Append(device);
        text.Append(". This cannot be undone.");
        return text;
    }

    ConfirmText ReplaceBody(const Storage::ItemList& items, const std::string_view device)
    {
        ConfirmText text;

        AppendItemNames(text, items);
        text.Append(items.Count == 1 ? " will replace the item with the same name on " :
                                       " will replace the items with the same names on ");
        text.Append(device);
        text.Append(".");
        return text;
    }
}
