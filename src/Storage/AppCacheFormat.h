#pragma once

#include "Storage/AppList.h"
#include "Storage/VolumeIdentity.h"

#include <span>

// The cache file of the app library. All numbers are little-endian. The file is: the header, then one block for each
// volume.
//
// Header, 32 bytes:
//   0  magic "PS2LCACH" (8)   8  version u16   10  header size u16   12  volume count u32
//   16 file size u32          20 sequence u32  24  CRC-32 u32        28  reserved u32 (0)
// The CRC-32 covers the whole file. The CRC field counts as 0.
//
// Volume block, 40 bytes, then the entries, then the text:
//   0  kind u8   1  port u8   2  reserved u16   4  serial u32   8  sectors u32   12 fingerprint u32
//   16 generation u32   20 last seen u32   24 entry count u32   28 text bytes u32   32 block size u32   36 reserved u32
// Entry, 24 bytes:
//   0  path offset u32   4  title offset u32   8  size u32   12 modified u32
//   16 path length u16   18 title length u16   20 flags u16   22 reserved u16
// The offsets point into the text of the block. The text has no end characters.
namespace Storage
{
    inline constexpr usize CACHE_HEADER_BYTES = 32;
    inline constexpr u16 CACHE_VERSION = 1;
    inline constexpr usize MAX_CACHE_VOLUMES = 16;

    // A larger file is not valid.
    inline constexpr usize MAX_CACHE_BYTES = 2u * 1024u * 1024u;

    struct CacheVolume
    {
        VolumeIdentity Identity;

        // The number of full walks that built the entries.
        u32 Generation = 0;

        // The sequence number of the last session that saw the volume.
        u32 LastSeen = 0;

        AppList Apps;
    };

    struct CacheImage
    {
        // The number of the last session that wrote the file.
        u32 Sequence = 0;

        CacheVolume Volumes[MAX_CACHE_VOLUMES];
        usize Count = 0;
    };

    enum class CacheDecode : u8
    {
        OK,
        TOO_SHORT,
        TOO_LARGE,
        BAD_MAGIC,
        BAD_VERSION,
        BAD_SIZE,
        BAD_CHECKSUM,
        BAD_VOLUME,
        BAD_ENTRY,
    };

    // The number of bytes of the file for `image`.
    [[nodiscard]] usize EncodedCacheSize(const CacheImage& image);

    // Writes the file to `bytes`. Returns false if `bytes` has less than `EncodedCacheSize` bytes.
    [[nodiscard]] bool EncodeCache(const CacheImage& image, std::span<u8> bytes);

    // Reads the file. `image` has the volumes of the file if the result is `OK`. Otherwise `image` is empty.
    [[nodiscard]] CacheDecode DecodeCache(std::span<const u8> bytes, CacheImage& image);

    [[nodiscard]] const char* DescribeCacheDecode(CacheDecode result);

    // The CRC-32 of the entries of a volume: paths, titles, sizes, dates and persistent flags. The list does not need
    // an order. The generation and the last seen number do not count.
    [[nodiscard]] u32 ContentCrcOf(const AppList& apps);
}

namespace Storage
{
    // Removes whole volumes until the file for `image` has at most `maxBytes`. The volume with the smallest `LastSeen`
    // goes first. Returns false if the header alone is larger than `maxBytes`.
    bool PruneCache(CacheImage& image, usize maxBytes);
}
