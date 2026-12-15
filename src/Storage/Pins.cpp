#include "Storage/Pins.h"

#include "Core/MoveItem.h"
#include "Storage/FileName.h"
#include "Storage/TransferRules.h"

namespace Storage
{
    namespace
    {
        Pin pins[MAX_PINS];
        usize count = 0;
        u32 version = 0;
        u32 detailsVersion = 0;

        Pin staging[MAX_PINS];

        bool IsSameFile(const std::string_view left, const std::string_view right)
        {
            return CompareNames(left, right) == 0;
        }

        // Returns `count` if no pin has this file.
        usize IndexOf(const std::string_view file)
        {
            for (usize i = 0; i < count; i++)
            {
                if (IsSameFile(pins[i].File.View(), file)) return i;
            }

            return count;
        }

        bool IsSameList(const Pin* const list, const usize listCount)
        {
            if (listCount != count) return false;

            for (usize i = 0; i < count; i++)
            {
                if (pins[i].File.View() != list[i].File.View()) return false;
            }

            return true;
        }
    }

    bool AddPin(const Pin& pin)
    {
        if (count == MAX_PINS || IsPinned(pin.File.View())) return false;

        pins[count++] = pin;
        version++;
        return true;
    }

    bool RemovePin(const std::string_view file)
    {
        const usize index = IndexOf(file);
        if (index == count) return false;

        for (usize i = index + 1; i < count; i++)
        {
            pins[i - 1] = pins[i];
        }

        count--;
        version++;
        return true;
    }

    usize RemovePinsInside(const std::string_view folder)
    {
        usize kept = 0;

        for (usize i = 0; i < count; i++)
        {
            if (!IsInsidePath(pins[i].File.View(), folder)) pins[kept++] = pins[i];
        }

        const usize removed = count - kept;
        if (removed == 0) return 0;

        count = kept;
        version++;
        return removed;
    }

    bool MovePin(const usize from, const usize to)
    {
        if (from >= count || to >= count || from == to) return false;

        Core::MoveItem(std::span<Pin>(pins, count), from, to);
        version++;
        return true;
    }

    void ReplacePins(const std::span<const Pin> next)
    {
        usize stagedCount = 0;
        for (const Pin& pin : next)
        {
            if (stagedCount == MAX_PINS) break;

            bool isRepeat = false;
            for (usize i = 0; i < stagedCount; i++)
            {
                isRepeat = isRepeat || IsSameFile(staging[i].File.View(), pin.File.View());
            }

            if (!isRepeat) staging[stagedCount++] = pin;
        }

        if (IsSameList(staging, stagedCount)) return;

        for (usize i = 0; i < stagedCount; i++)
        {
            pins[i] = staging[i];
        }

        count = stagedCount;
        version++;
    }

    bool IsPinned(const std::string_view file)
    {
        return IndexOf(file) != count;
    }

    usize PinCount()
    {
        return count;
    }

    const Pin& PinAt(const usize index)
    {
        return pins[index];
    }

    u32 PinVersion()
    {
        return version;
    }

    void UpdatePinDetails(const AppCatalogue& apps, const bool isCatalogueNew)
    {
        if (!isCatalogueNew && detailsVersion == version) return;

        detailsVersion = version;

        for (usize i = 0; i < count; i++)
        {
            for (usize app = 0; app < apps.Count(); app++)
            {
                const AppEntry entry = apps.At(app);
                if (IsSameFile(entry.Path, pins[i].File.View())) pins[i].Size = entry.Size;
            }
        }
    }
}
