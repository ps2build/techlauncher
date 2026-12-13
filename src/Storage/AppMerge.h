#pragma once

#include "Storage/AppList.h"

namespace Storage
{
    // How a walk of a volume differs from the cached list of the volume. A program is the same if the path, the size and
    // the date are the same.
    struct CacheDelta
    {
        usize Same = 0;

        // Programs in both lists with another size or date.
        usize Changed = 0;

        // Programs that only the walk has.
        usize Added = 0;

        // Programs that only the cache has. The count is 0 while the walk is not complete.
        usize Removed = 0;
    };

    // The walk of a volume is not valid for the cache if more than half of the programs differ, and at least
    // `MIN_STALE_PROGRAMS` programs were compared.
    inline constexpr usize MIN_STALE_PROGRAMS = 8;

    [[nodiscard]] CacheDelta CompareWithCache(const AppList& cached, const AppList& walked, bool isWalkComplete);

    [[nodiscard]] bool IsCacheStale(const CacheDelta& delta);

    // The list that the screens show while a walk runs: all programs of `walked`, and the programs of `cached` that
    // the walk did not find yet, if `keepUnseen` is true. A program that is in both lists has the values of `walked`
    // and the persistent flags of `cached`, if the size and the date are the same. The list has no order.
    [[nodiscard]] AppList MergeApps(const AppList& cached, const AppList& walked, bool keepUnseen);
}
