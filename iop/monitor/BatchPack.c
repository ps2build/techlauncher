#include "BatchPack.h"

#include <string.h>

#define MAX_NAME_LENGTH 255u

uint32_t monitor_entry_bytes(const uint32_t name_length)
{
    return (uint32_t)sizeof(struct monitor_entry) + ((name_length + 1u + 3u) & ~3u);
}

void monitor_batch_begin(struct monitor_batch* const batch, const uint32_t generation, const uint32_t cursor)
{
    batch->generation = generation;
    batch->status = MONITOR_STATUS_OK;
    batch->count = 0;
    batch->next_cursor = cursor;
    batch->is_last = 0;
    batch->used_bytes = 0;
}

int monitor_batch_add(struct monitor_batch* const batch, const struct monitor_entry_fields* const fields)
{
    uint32_t length = (uint32_t)strlen(fields->name);
    if (length > MAX_NAME_LENGTH) length = MAX_NAME_LENGTH;

    const uint32_t bytes = monitor_entry_bytes(length);
    if (batch->used_bytes + bytes > MONITOR_BATCH_DATA_BYTES) return 0;

    uint8_t* const slot = batch->data + batch->used_bytes;
    struct monitor_entry header;
    header.size = fields->size;
    header.year = fields->year;
    header.month = fields->month;
    header.day = fields->day;
    header.flags = fields->is_directory ? MONITOR_ENTRY_DIRECTORY : 0;
    header.name_length = (uint8_t)length;
    header.hour = fields->hour;
    header.minute = fields->minute;

    memcpy(slot, &header, sizeof header);
    memset(slot + sizeof header, 0, bytes - sizeof header);
    memcpy(slot + sizeof header, fields->name, length);

    batch->used_bytes += bytes;
    batch->count++;
    batch->next_cursor++;
    return 1;
}
