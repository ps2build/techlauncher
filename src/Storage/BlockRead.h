#pragma once

#include "Core/Types.h"

#include <cstdio>
#include <string_view>

namespace Storage
{
    // The IOP writes file data by DMA. A read into a buffer that shares a cache line with other data can lose bytes,
    // thus these functions read into a block of whole cache lines.

    inline constexpr usize READ_PIECE_BYTES = 4 * 1024;

    // Opens `path` for reading with no stream buffer, so that each `ReadStream` piece goes to the device as one read.
    [[nodiscard]] std::FILE* OpenStream(const char* path);

    // Reads up to `count` bytes from a file of `OpenStream` into `out`, in pieces of `READ_PIECE_BYTES`. Returns the
    // number of bytes. Check `std::ferror` for an error.
    [[nodiscard]] usize ReadStream(std::FILE* file, void* out, usize count);

    // The most bytes for one read on the device of `path`. An MMCE keeps the SIO2 bus, which the pad also uses, for
    // the whole read, thus a read there is one piece.
    [[nodiscard]] usize ReadPieceOf(std::string_view path, usize blockBytes);

    // Reads up to `count` bytes from `file` into `block` in reads of at most `piece` bytes. `block` has 64-byte
    // alignment. Returns the number of bytes, or -1 if a read failed.
    [[nodiscard]] int ReadPieces(int file, u8* block, usize count, usize piece);
}
