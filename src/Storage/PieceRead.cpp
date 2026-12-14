#include "Storage/BlockRead.h"

#include <algorithm>

#include <unistd.h>

namespace Storage
{
    int ReadPieces(const int file, u8* const block, const usize count, const usize piece)
    {
        usize done = 0;

        while (done < count)
        {
            const usize wanted = std::min(count - done, piece);
            const int got = static_cast<int>(read(file, block + done, wanted));
            if (got < 0) return -1;

            done += static_cast<usize>(got);
            if (static_cast<usize>(got) < wanted) break;
        }

        return static_cast<int>(done);
    }
}
