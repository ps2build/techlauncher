#pragma once

#include "Protocol.h"

void monitor_batch_begin(struct monitor_batch* batch, uint32_t generation, uint32_t cursor);

struct monitor_entry_fields
{
    const char* name;
    uint32_t size;
    uint16_t year;
    uint8_t month;
    uint8_t day;
    uint8_t hour;
    uint8_t minute;
    uint8_t is_directory;
};

// Returns 0 if the entry does not fit in the batch. The batch does not change then.
int monitor_batch_add(struct monitor_batch* batch, const struct monitor_entry_fields* fields);

// Returns the number of bytes of an entry with this name length, with the name end and the padding.
uint32_t monitor_entry_bytes(uint32_t name_length);
