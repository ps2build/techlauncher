#include "Storage/AppMerge.h"

#include <algorithm>
#include <memory>

namespace Storage
{
    namespace
    {
        // The indices of the list in the order of the paths. Paths are compared byte for byte.
        class PathIndex
        {
        public:
            explicit PathIndex(const AppList& list) : _list(list), _order(std::make_unique<u32[]>(list.Count()))
            {
                for (usize i = 0; i < list.Count(); i++) _order[i] = static_cast<u32>(i);

                std::sort(_order.get(), _order.get() + list.Count(),
                          [&list](const u32 left, const u32 right) { return list.At(left).Path < list.At(right).Path; });
            }

            // Returns the index in the list, or `Count` of the list if the path is not in it.
            [[nodiscard]] usize Find(const std::string_view path) const
            {
                usize low = 0;
                usize high = _list.Count();

                while (low < high)
                {
                    const usize middle = (low + high) / 2;
                    const std::string_view candidate = _list.At(_order[middle]).Path;

                    if (candidate == path) return _order[middle];

                    if (candidate < path) low = middle + 1;
                    else high = middle;
                }

                return _list.Count();
            }

        private:
            const AppList& _list;
            std::unique_ptr<u32[]> _order;
        };

        bool IsSameFile(const AppEntry& left, const AppEntry& right)
        {
            return left.Size == right.Size && left.Modified == right.Modified;
        }
    }

    CacheDelta CompareWithCache(const AppList& cached, const AppList& walked, const bool isWalkComplete)
    {
        CacheDelta delta;
        if (walked.IsEmpty() && !isWalkComplete) return delta;

        const PathIndex cachedIndex(cached);
        const PathIndex walkedIndex(walked);

        for (usize i = 0; i < walked.Count(); i++)
        {
            const AppEntry entry = walked.At(i);
            const usize found = cachedIndex.Find(entry.Path);

            if (found == cached.Count()) delta.Added++;
            else if (IsSameFile(entry, cached.At(found))) delta.Same++;
            else delta.Changed++;
        }

        if (!isWalkComplete) return delta;

        for (usize i = 0; i < cached.Count(); i++)
        {
            if (walkedIndex.Find(cached.At(i).Path) == walked.Count()) delta.Removed++;
        }

        return delta;
    }

    bool IsCacheStale(const CacheDelta& delta)
    {
        const usize different = delta.Changed + delta.Added + delta.Removed;
        const usize total = delta.Same + different;

        return total >= MIN_STALE_PROGRAMS && different * 2 > total;
    }

    AppList MergeApps(const AppList& cached, const AppList& walked, const bool keepUnseen)
    {
        AppList merged;
        const PathIndex cachedIndex(cached);

        for (usize i = 0; i < walked.Count(); i++)
        {
            AppEntry entry = walked.At(i);
            const usize found = cachedIndex.Find(entry.Path);

            if (found != cached.Count() && IsSameFile(entry, cached.At(found)))
            {
                entry.Flags |= cached.At(found).Flags & APP_PERSISTENT_FLAGS;
            }

            if (!merged.Add(entry)) return merged;
        }

        if (!keepUnseen) return merged;

        const PathIndex walkedIndex(walked);
        for (usize i = 0; i < cached.Count(); i++)
        {
            const AppEntry entry = cached.At(i);
            if (walkedIndex.Find(entry.Path) != walked.Count()) continue;

            if (!merged.Add(entry)) return merged;
        }

        return merged;
    }
}
