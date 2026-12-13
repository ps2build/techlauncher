#pragma once

#include "Storage/AppCacheFormat.h"

namespace Storage
{
    // The cache file is "launcher.cache" in the folder of the program, on the boot device. A device that is not a memory
    // card or a USB drive, for example "host:" or a disc, is not written: the cache then stays in memory only.

    // The memory card keeps at most this many bytes. The other devices keep `MAX_CACHE_BYTES`.
    inline constexpr usize MEMORY_CARD_CACHE_BYTES = 64 * 1024;

    // Sets the file from `program`, the first argument of the program. Call this function before `StartWorker`.
    void StartAppCache(const char* program);

    // The worker thread calls these functions.

    // Reads the file when the boot device is ready, and does the next step of a write. If the boot device does not
    // become ready in a few seconds, the cache is not used.
    void ServiceAppCache();

    // True when the read of the file ended, with or without a cache, or when the file is not used.
    [[nodiscard]] bool IsAppCacheSettled();

    // Moves the cache that the read found into `image`. Returns false if there is none, or if it was taken already.
    [[nodiscard]] bool TakeLoadedCache(CacheImage& image);

    // True if the cache came from the temporary file, because the final file was missing or not valid. The final file
    // needs a write.
    [[nodiscard]] bool IsAppCacheRecovered();

    // True if a write can start now: the read ended without an error, the file can be written, and its device is ready.
    [[nodiscard]] bool CanWriteAppCache();

    // Writes `image` to the file. The write has these steps: write a temporary file, check it, remove the old file,
    // write the final file, check it, remove the temporary file. The worker does one step in each tick. The read of the
    // file uses the temporary file if the final file is missing.
    void BeginAppCacheWrite(CacheImage image);

    [[nodiscard]] bool IsAppCacheWriting();

    // Does the steps of a running write until it ends. It does nothing if no write runs.
    void FinishAppCacheWrite();

    // The worker thread calls this function when a launch pause is requested. It finishes the steps that must not stop
    // and drops the rest of the write.
    void StopAppCacheForLaunch();
}
