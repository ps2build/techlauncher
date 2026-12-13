#pragma once

#include "Core/Types.h"

#include "Protocol.h"

#include <string_view>

namespace Storage
{
    struct BatchItem
    {
        std::string_view Name;
        u32 Size = 0;
        u16 Year = 0;
        u8 Month = 0;
        u8 Day = 0;
        u8 Hour = 0;
        u8 Minute = 0;
        bool IsDirectory = false;
    };

    // Reads the entries of a batch that the monitor sent. The reader checks every length against the batch, thus a
    // damaged batch ends the reading early.
    class BatchReader
    {
    public:
        explicit BatchReader(const monitor_batch& batch);

        // Returns false at the last entry, or at an entry that does not fit in the batch.
        [[nodiscard]] bool Next(BatchItem& item);

    private:
        const monitor_batch& _batch;
        u32 _offset = 0;
        u32 _index = 0;
        u32 _used = 0;
    };
}
