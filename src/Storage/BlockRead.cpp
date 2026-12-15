#include "Storage/BlockRead.h"

#include "Storage/Device.h"
#include "Storage/Path.h"

#include <algorithm>
#include <cstring>

namespace Storage
{
    std::FILE* OpenStream(const char* const path)
    {
        std::FILE* const file = std::fopen(path, "rb");
        if (file != nullptr) std::setvbuf(file, nullptr, _IONBF, 0);

        return file;
    }

    usize ReadStream(std::FILE* const file, void* const out, const usize count)
    {
        alignas(64) u8 piece[READ_PIECE_BYTES];
        u8* const target = static_cast<u8*>(out);
        usize done = 0;

        while (done < count)
        {
            const usize wanted = std::min(count - done, READ_PIECE_BYTES);
            const usize got = std::fread(piece, 1, wanted, file);
            std::memcpy(target + done, piece, got);
            done += got;

            if (got < wanted) break;
        }

        return done;
    }

    usize ReadPieceOf(const std::string_view path, const usize blockBytes)
    {
        DeviceId device = DeviceId::HOST;
        const bool isMmce = FindDevice(path, device) && Describe(device).Kind == DeviceKind::MMCE;

        return isMmce ? std::min(blockBytes, READ_PIECE_BYTES) : blockBytes;
    }
}
