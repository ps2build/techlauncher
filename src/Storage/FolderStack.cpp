#include "Storage/FolderStack.h"

#include "Storage/AppList.h"

#include <cstring>
#include <new>

namespace Storage
{
    namespace
    {
        constexpr usize FIRST_CAPACITY = 4096;

        // An item is the path, then the path length and the depth. The item ends at the top of the stack.
        constexpr usize TRAILER_BYTES = 2;
    }

    bool FolderStack::Push(const std::string_view path, const u8 depth)
    {
        if (path.empty() || path.size() > MAX_APP_PATH) return false;

        const usize itemBytes = path.size() + TRAILER_BYTES;
        if (_size + itemBytes > MAX_BYTES) return false;

        if (_size + itemBytes > _capacity)
        {
            usize capacity = _capacity == 0 ? FIRST_CAPACITY : _capacity;
            while (capacity < _size + itemBytes) capacity *= 2;

            std::unique_ptr<char[]> grown(new (std::nothrow) char[capacity]);
            if (!grown) return false;

            if (_size > 0) std::memcpy(grown.get(), _data.get(), _size);
            _data = std::move(grown);
            _capacity = capacity;
        }

        std::memcpy(_data.get() + _size, path.data(), path.size());
        _data[_size + path.size()] = static_cast<char>(path.size() - 1);
        _data[_size + path.size() + 1] = static_cast<char>(depth);
        _size += itemBytes;
        return true;
    }

    bool FolderStack::Pop(Path& path, u8& depth)
    {
        if (_size == 0) return false;

        depth = static_cast<u8>(_data[_size - 1]);
        const usize length = static_cast<u8>(_data[_size - 2]) + 1;

        path.Assign({_data.get() + _size - TRAILER_BYTES - length, length});
        _size -= length + TRAILER_BYTES;
        return true;
    }

    void FolderStack::Clear()
    {
        _size = 0;
    }
}
