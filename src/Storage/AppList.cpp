#include "Storage/AppList.h"

#include "Core/Sort.h"
#include "Storage/FileName.h"

#include <algorithm>
#include <cstring>
#include <new>

namespace Storage
{
    namespace
    {
        constexpr usize FIRST_SLOT_CAPACITY = 32;
        constexpr usize FIRST_TEXT_CAPACITY = 2048;

        // The offsets are 32 bits.
        constexpr usize MAX_TEXT_BYTES = 0xFFFFFFFFu;

        template <typename T>
        std::unique_ptr<T[]> MakeArray(const usize count)
        {
            return std::unique_ptr<T[]>(new (std::nothrow) T[count]);
        }

        bool IsDirectlyIn(const std::string_view path, const std::string_view folder)
        {
            return path.size() > folder.size() + 1 && path.starts_with(folder) && path[folder.size()] == '/' &&
                   path.find('/', folder.size() + 1) == std::string_view::npos;
        }
    }

    AppList::AppList(const AppList& other)
    {
        *this = other;
    }

    AppList& AppList::operator=(const AppList& other)
    {
        if (this == &other) return *this;

        Clear();
        if (other._count == 0) return *this;

        _slots = MakeArray<Slot>(other._count);
        _text = MakeArray<char>(other._textSize);
        if (!_slots || !_text)
        {
            _slots.reset();
            _text.reset();
            return *this;
        }

        std::copy(other._slots.get(), other._slots.get() + other._count, _slots.get());
        std::memcpy(_text.get(), other._text.get(), other._textSize);
        _count = other._count;
        _slotCapacity = other._count;
        _textSize = other._textSize;
        _textCapacity = other._textSize;
        return *this;
    }

    AppEntry AppList::At(const usize index) const
    {
        const Slot& slot = _slots[index];

        AppEntry entry;
        entry.Path = TextOf(slot.PathOffset, slot.PathLength);
        entry.Name = TextOf(slot.NameOffset, slot.NameLength);
        entry.Size = slot.Size;
        entry.Modified = slot.Modified;
        entry.Flags = slot.Flags;
        entry.Device = slot.Device;
        return entry;
    }

    std::string_view AppList::TextOf(const u32 offset, const u16 length) const
    {
        return {_text.get() + offset, length};
    }

    bool AppList::AppendText(const std::string_view text, u32& offset)
    {
        if (_textSize + text.size() > MAX_TEXT_BYTES) return false;

        if (_textSize + text.size() > _textCapacity)
        {
            usize capacity = _textCapacity == 0 ? FIRST_TEXT_CAPACITY : _textCapacity;
            while (capacity < _textSize + text.size()) capacity *= 2;

            std::unique_ptr<char[]> grown = MakeArray<char>(capacity);
            if (!grown) return false;

            if (_textSize > 0) std::memcpy(grown.get(), _text.get(), _textSize);
            _text = std::move(grown);
            _textCapacity = capacity;
        }

        offset = static_cast<u32>(_textSize);
        if (!text.empty()) std::memcpy(_text.get() + _textSize, text.data(), text.size());
        _textSize += text.size();
        return true;
    }

    void AppList::GrowSlots()
    {
        const usize capacity = _slotCapacity == 0 ? FIRST_SLOT_CAPACITY : _slotCapacity * 2;

        std::unique_ptr<Slot[]> grown = MakeArray<Slot>(capacity);
        if (!grown) return;

        std::copy(_slots.get(), _slots.get() + _count, grown.get());
        _slots = std::move(grown);
        _slotCapacity = capacity;
    }

    bool AppList::MakeSlot(const AppEntry& entry, Slot& slot)
    {
        const bool isValid = !entry.Path.empty() && entry.Path.size() <= MAX_APP_PATH && entry.Name.size() <= MAX_APP_NAME;
        if (!isValid) return false;

        slot.Size = entry.Size;
        slot.Modified = entry.Modified;
        slot.Flags = entry.Flags;
        slot.Device = entry.Device;
        slot.PathLength = static_cast<u16>(entry.Path.size());
        slot.NameLength = static_cast<u16>(entry.Name.size());

        return AppendText(entry.Path, slot.PathOffset) && AppendText(entry.Name, slot.NameOffset);
    }

    bool AppList::Add(const AppEntry& entry)
    {
        if (_count == MAX_APPS) return false;

        if (_count == _slotCapacity) GrowSlots();
        if (_count == _slotCapacity) return false;

        Slot slot;
        if (!MakeSlot(entry, slot)) return false;

        _slots[_count++] = slot;
        return true;
    }

    void AppList::Replace(const usize index, const AppEntry& entry)
    {
        Slot slot;
        if (!MakeSlot(entry, slot)) return;

        _slots[index] = slot;
    }

    void AppList::SetFlags(const usize index, const u16 flags)
    {
        _slots[index].Flags = flags;
    }

    void AppList::SetDevice(const DeviceId device)
    {
        for (usize i = 0; i < _count; i++) _slots[i].Device = device;
    }

    usize AppList::Find(const std::string_view path) const
    {
        for (usize i = 0; i < _count; i++)
        {
            if (TextOf(_slots[i].PathOffset, _slots[i].PathLength) == path) return i;
        }

        return _count;
    }

    usize AppList::FindInFolder(const std::string_view folder) const
    {
        usize found = _count;

        for (usize i = 0; i < _count; i++)
        {
            if (!IsDirectlyIn(TextOf(_slots[i].PathOffset, _slots[i].PathLength), folder)) continue;

            if (found != _count) return _count;

            found = i;
        }

        return found;
    }

    usize AppList::CountOf(const DeviceId device) const
    {
        usize count = 0;
        for (usize i = 0; i < _count; i++)
        {
            if (_slots[i].Device == device) count++;
        }

        return count;
    }

    void AppList::SortByName()
    {
        const auto comesBefore = [this](const Slot& left, const Slot& right)
        {
            const int order = CompareNames(TextOf(left.NameOffset, left.NameLength),
                                           TextOf(right.NameOffset, right.NameLength));
            if (order != 0) return order < 0;

            return CompareNames(TextOf(left.PathOffset, left.PathLength), TextOf(right.PathOffset, right.PathLength)) <
                   0;
        };

        Core::Sort(_slots.get(), _count, comesBefore);
    }

    void AppList::Clear()
    {
        _slots.reset();
        _text.reset();
        _count = 0;
        _slotCapacity = 0;
        _textSize = 0;
        _textCapacity = 0;
    }
}
