#pragma once

#include "Core/Types.h"

#include <utility>

namespace Core
{
    namespace SortDetail
    {
        template <typename T, typename Less>
        void SiftDown(T* const items, usize root, const usize count, const Less& less)
        {
            while (true)
            {
                usize child = 2 * root + 1;
                if (child >= count) return;

                if (child + 1 < count && less(items[child], items[child + 1])) child++;
                if (!less(items[root], items[child])) return;

                std::swap(items[root], items[child]);
                root = child;
            }
        }
    }

    // Heap sort. Each use adds less than 1 KiB of code, where std::sort adds up to 9 KiB. The order of equal items is
    // not kept.
    template <typename T, typename Less>
    void Sort(T* const items, const usize count, const Less& less)
    {
        if (count < 2) return;

        for (usize start = count / 2; start-- > 0;)
        {
            SortDetail::SiftDown(items, start, count, less);
        }

        for (usize end = count - 1; end > 0; end--)
        {
            std::swap(items[0], items[end]);
            SortDetail::SiftDown(items, 0, end, less);
        }
    }
}
