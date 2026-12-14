#pragma once

#include <stdint.h>

#define MONITOR_DEVICE_COUNT 6u

#define MONITOR_DEVICE_CARD_1 0u
#define MONITOR_DEVICE_CARD_2 1u
#define MONITOR_DEVICE_USB 2u
#define MONITOR_DEVICE_MMCE_1 3u
#define MONITOR_DEVICE_MMCE_2 4u
#define MONITOR_DEVICE_DISC 5u

// Values of `disc_type`. They are the values of `sceCdGetDiskType`.
#define MONITOR_DISC_NONE 0x00u
#define MONITOR_DISC_DETECTING 0x01u
#define MONITOR_DISC_DETECTING_DVD_DUAL 0x04u
#define MONITOR_DISC_PS1_CD 0x10u
#define MONITOR_DISC_PS1_CD_AUDIO 0x11u
#define MONITOR_DISC_PS2_CD 0x12u
#define MONITOR_DISC_PS2_CD_AUDIO 0x13u
#define MONITOR_DISC_PS2_DVD 0x14u
#define MONITOR_DISC_DVD_VIDEO 0xFEu

// Values of `sceCdMmode`.
#define MONITOR_MEDIA_MODE_CD 1
#define MONITOR_MEDIA_MODE_DVD 2

#define MONITOR_SERVER_CARDS 0x4C500001
#define MONITOR_SERVER_USB 0x4C500002

#define MONITOR_COMMAND_BIND_TABLE 1u
#define MONITOR_COMMAND_LIST 2u
#define MONITOR_COMMAND_CLOSE 3u
#define MONITOR_COMMAND_REFRESH_SIZE 4u
#define MONITOR_COMMAND_PROBE_MMCE 5u

enum monitor_state
{
    MONITOR_STATE_ABSENT = 0,
    MONITOR_STATE_PROBING,
    MONITOR_STATE_MOUNTING,
    MONITOR_STATE_READY,
    MONITOR_STATE_SLOW,
    MONITOR_STATE_UNRESPONSIVE,
    MONITOR_STATE_REMOVED,
    MONITOR_STATE_COUNT
};

#define MONITOR_FREE_UNKNOWN 0xFFFFFFFFu

// Values of `size_phase`. `MONITOR_SIZE_STARTED` shows that the IOP reads the free space of the card now.
// `MONITOR_SIZE_DONE` shows that the IOP does not use the card for the request any more.
#define MONITOR_SIZE_IDLE 0u
#define MONITOR_SIZE_STARTED 1u
#define MONITOR_SIZE_DONE 2u

// One slot is 16 bytes. `free_kib` is the free space of a memory card in KiB. The card poll thread of the IOP sets it
// after a request of `MONITOR_COMMAND_REFRESH_SIZE`. `size_token` is the token of the request that `size_phase`
// describes. The token is 0 until the first request.
struct monitor_slot
{
    uint8_t state;
    uint8_t size_phase;
    uint16_t generation;
    uint32_t free_kib;
    uint32_t latency_ms;
    uint32_t size_token;
};

// The IOP writes the whole table by one DMA. `sequence_head` and `sequence_tail` have the same value in a table that
// is complete. `disc_type` is the last disc type that the drive gave. The table fills whole EE cache lines of 64 bytes:
// a dirty line that it shares with other data can write old table bytes over the DMA.
struct monitor_table
{
    uint32_t sequence_head;
    struct monitor_slot slots[MONITOR_DEVICE_COUNT];
    uint32_t disc_type;
    uint32_t reserved[5];
    uint32_t sequence_tail;
};

#define MONITOR_PATH_BYTES 256u

// The request is 288 bytes. `table_address` is used by `MONITOR_COMMAND_BIND_TABLE`. `device` of
// `MONITOR_COMMAND_REFRESH_SIZE` is a memory card, and `size_token` is a token that is not 0. The command returns at
// once. The IOP shows the token in the slot with the phase `MONITOR_SIZE_STARTED` before it reads the free space, and
// with the phase `MONITOR_SIZE_DONE` after it. The IOP does not start a request that is older than
// `MONITOR_REFRESH_WINDOW_MS`. `cursor` is the number of entries that earlier batches of the same listing carried.
// `device` of `MONITOR_COMMAND_PROBE_MMCE` is an MMCE slot. The command returns after the probe.
struct monitor_request
{
    uint32_t command;
    uint32_t device;
    uint32_t generation;
    uint32_t cursor;
    uint32_t table_address;
    uint32_t size_token;
    uint32_t reserved[2];
    char path[MONITOR_PATH_BYTES];
};

#define MONITOR_BATCH_BYTES 4096u
#define MONITOR_BATCH_DATA_BYTES (MONITOR_BATCH_BYTES - 32u)

#define MONITOR_STATUS_OK 0u
#define MONITOR_STATUS_OPEN_FAILED 1u
#define MONITOR_STATUS_NOT_BOUND 2u
#define MONITOR_STATUS_BAD_REQUEST 3u

// The reply is 4096 bytes. `count` entries follow in `data`. Each entry is a `monitor_entry` and its name, which ends
// with 0 and is padded to a multiple of 4 bytes.
struct monitor_batch
{
    uint32_t generation;
    uint32_t status;
    uint32_t count;
    uint32_t next_cursor;
    uint32_t is_last;
    uint32_t used_bytes;
    uint32_t reserved[2];
    uint8_t data[MONITOR_BATCH_DATA_BYTES];
};

#define MONITOR_ENTRY_DIRECTORY 1u

struct monitor_entry
{
    uint32_t size;
    uint16_t year;
    uint8_t month;
    uint8_t day;
    uint8_t flags;
    uint8_t name_length;
    uint8_t hour;
    uint8_t minute;
};

_Static_assert(sizeof(struct monitor_slot) == 16, "slot");
_Static_assert(sizeof(struct monitor_table) == 128, "table");
_Static_assert(sizeof(struct monitor_request) == 288, "request");
_Static_assert(sizeof(struct monitor_batch) == MONITOR_BATCH_BYTES, "batch");
_Static_assert(sizeof(struct monitor_entry) == 12, "entry");
