#pragma once

#include "Core/Types.h"
#include "Storage/Path.h"

#include <memory>
#include <string_view>

namespace Storage
{
    // The folders that a walk still has to read. The last folder pushed is the first folder popped. The paths are in
    // one block of text that grows on demand, thus an empty stack has no storage.
    class FolderStack
    {
    public:
        // Returns false if the stack holds `MAX_BYTES` already, or if the path is empty or too long.
        bool Push(std::string_view path, u8 depth);

        // Returns false if the stack is empty.
        bool Pop(Path& path, u8& depth);

        [[nodiscard]] bool IsEmpty() const { return _size == 0; }

        void Clear();

        static constexpr usize MAX_BYTES = 256 * 1024;

    private:
        std::unique_ptr<char[]> _data;
        usize _size = 0;
        usize _capacity = 0;
    };
}
