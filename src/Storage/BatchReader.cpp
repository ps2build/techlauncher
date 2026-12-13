#include "Storage/BatchReader.h"

#include <cstring>

namespace Storage
{
    namespace
    {
        constexpr u32 NAME_ALIGNMENT = 4;

        u32 PaddedNameBytes(const u32 nameLength)
        {
            return (nameLength + 1 + NAME_ALIGNMENT - 1) & ~(NAME_ALIGNMENT - 1);
        }
    }

    BatchReader::BatchReader(const monitor_batch& batch) : _batch(batch)
    {
        _used = batch.used_bytes < MONITOR_BATCH_DATA_BYTES ? batch.used_bytes : MONITOR_BATCH_DATA_BYTES;
    }

    bool BatchReader::Next(BatchItem& item)
    {
        if (_index >= _batch.count || _offset + sizeof(monitor_entry) > _used) return false;

        monitor_entry header;
        std::memcpy(&header, _batch.data + _offset, sizeof(header));

        const u32 nameBytes = PaddedNameBytes(header.name_length);
        const u32 total = static_cast<u32>(sizeof(monitor_entry)) + nameBytes;
        if (_offset + total > _used) return false;

        item.Name = std::string_view(reinterpret_cast<const char*>(_batch.data + _offset + sizeof(header)), header.name_length);
        item.Size = header.size;
        item.Year = header.year;
        item.Month = header.month;
        item.Day = header.day;
        item.Hour = header.hour;
        item.Minute = header.minute;
        item.IsDirectory = (header.flags & MONITOR_ENTRY_DIRECTORY) != 0;

        _offset += total;
        _index++;
        return true;
    }
}
