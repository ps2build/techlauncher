#pragma once

#include "Core/Types.h"

#include <algorithm>
#include <cstring>
#include <string_view>

namespace Core
{
    // A line of text with a cursor and a length limit. `CAPACITY` is the largest limit that the buffer can have.
    template <usize CAPACITY>
    class EditBuffer
    {
    public:
        // The limit is cut to `CAPACITY`. The cursor goes to the end of the text.
        void Reset(const std::string_view text, const usize limit)
        {
            _limit = limit < CAPACITY ? limit : CAPACITY;
            _size = 0;
            _cursor = 0;
            _data[0] = 0;
            Insert(text, nullptr);
        }

        // Inserts at the cursor. A character that `accepts` refuses is dropped, and so is a character after the limit.
        // `accepts` can be null. Returns false if a character was dropped.
        bool Insert(const std::string_view text, bool (*accepts)(char))
        {
            bool isComplete = true;

            for (const char character : text)
            {
                const bool isAccepted = accepts == nullptr || accepts(character);

                if (!isAccepted || _size >= _limit)
                {
                    isComplete = false;
                    continue;
                }

                std::memmove(_data + _cursor + 1, _data + _cursor, _size - _cursor);
                _data[_cursor] = character;
                _cursor++;
                _size++;
                _data[_size] = 0;
            }

            return isComplete;
        }

        // Removes the character before the cursor.
        void Backspace()
        {
            if (_cursor == 0) return;

            std::memmove(_data + _cursor - 1, _data + _cursor, _size - _cursor);
            _cursor--;
            _size--;
            _data[_size] = 0;
        }

        // The cursor stays between 0 and the size.
        void MoveCursor(const i32 step)
        {
            const i32 target = std::clamp(static_cast<i32>(_cursor) + step, 0, static_cast<i32>(_size));

            _cursor = static_cast<usize>(target);
        }

        [[nodiscard]] std::string_view View() const { return {_data, _size}; }
        [[nodiscard]] usize Size() const { return _size; }
        [[nodiscard]] usize Limit() const { return _limit; }
        [[nodiscard]] usize Cursor() const { return _cursor; }

    private:
        char _data[CAPACITY + 1] = {};
        usize _size = 0;
        usize _cursor = 0;
        usize _limit = CAPACITY;
    };
}
