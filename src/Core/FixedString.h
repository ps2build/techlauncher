#pragma once

#include "Core/Types.h"

#include <cstring>
#include <string_view>

namespace Core
{
    // A string with its storage inside the object. It always ends with a 0 character.
    // Text that does not fit is cut. `IsCut` then returns true.
    template <usize CAPACITY>
    class FixedString
    {
    public:
        FixedString() = default;
        explicit FixedString(const std::string_view text) { Assign(text); }

        void Clear()
        {
            _size = 0;
            _isCut = false;
            _data[0] = 0;
        }

        void Assign(const std::string_view text)
        {
            Clear();
            Append(text);
        }

        void Append(const std::string_view text)
        {
            const usize space = CAPACITY - 1 - _size;
            const usize count = text.size() < space ? text.size() : space;

            std::memcpy(_data + _size, text.data(), count);
            _size += count;
            _data[_size] = 0;
            _isCut = _isCut || count < text.size();
        }

        void Truncate(const usize size)
        {
            if (size >= _size) return;

            _size = size;
            _data[_size] = 0;
        }

        [[nodiscard]] const char* CStr() const { return _data; }
        [[nodiscard]] std::string_view View() const { return {_data, _size}; }
        [[nodiscard]] usize Size() const { return _size; }
        [[nodiscard]] bool IsEmpty() const { return _size == 0; }
        [[nodiscard]] bool IsCut() const { return _isCut; }

    private:
        char _data[CAPACITY] = {};
        usize _size = 0;
        bool _isCut = false;
    };
}
