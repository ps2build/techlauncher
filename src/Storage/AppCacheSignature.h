#pragma once

#include "Storage/AppCacheFormat.h"

namespace Storage
{
    // A number for what the cache file keeps about the volumes: the key and the apps of each volume. The sequence, the
    // generation and the last seen number do not count, because they change in each session. Two images with the same
    // volumes and apps give the same number.
    [[nodiscard]] u32 ContentSignatureOf(const CacheImage& image);
}
