#pragma once

#include "Storage/Directory.h"
#include "Storage/SortMode.h"

#include <string_view>

namespace Storage
{
    // True if `left` is listed before `right`. Folders come first. Then the order depends on `mode`:
    //   NAME     alphabetical order by name.
    //   CHANGED  newest first. An entry without a date comes last.
    //   SIZE     largest first. A folder has no size, thus folders keep the order of their names.
    //   TITLE    alphabetical order by `leftTitle` and `rightTitle`.
    // Entries that are equal in the main order are in alphabetical order by name. The case of a letter makes no
    // difference.
    [[nodiscard]] bool EntryComesBefore(SortMode mode, const Entry& left, std::string_view leftTitle,
                                        const Entry& right, std::string_view rightTitle);
}
