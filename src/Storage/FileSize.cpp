#include "Storage/FileSize.h"

#include <cstdio>

namespace Storage
{
    u32 SizeOfFile(const char* const path)
    {
        FILE* const file = std::fopen(path, "rb");
        if (file == nullptr) return 0;

        const bool isSeeked = std::fseek(file, 0, SEEK_END) == 0;
        const long size = isSeeked ? std::ftell(file) : -1;
        std::fclose(file);

        return size < 0 ? 0 : static_cast<u32>(size);
    }
}
