#pragma once

#include "Protocol.h"

#define MONITOR_SLOW_MS 2000u
#define MONITOR_UNRESPONSIVE_MS 8000u
#define MONITOR_MOUNT_ATTEMPT_LIMIT 5u
#define MONITOR_REFRESH_WINDOW_MS 1000u

// The system clock of the IOP runs at 36.864 MHz.
#define MONITOR_TICKS_PER_MS 36864u

// The value of `sceMcTypePS2`.
#define MONITOR_CARD_TYPE_PS2 2

enum monitor_media
{
    MONITOR_MEDIA_NONE = 0,
    MONITOR_MEDIA_DETECTED,
    MONITOR_MEDIA_OPENABLE
};

enum monitor_disc_class
{
    MONITOR_DISC_EMPTY = 0,
    MONITOR_DISC_SPINNING,
    MONITOR_DISC_READABLE,
    MONITOR_DISC_OTHER
};

struct monitor_machine
{
    uint8_t state;
    uint8_t has_probed;
    uint16_t generation;
    uint32_t mount_attempts;
};

// An observation is the result of one probe and the age of the file operation that runs now, in milliseconds. The age
// is 0 if no operation runs.
struct monitor_observation
{
    uint8_t media;
    uint32_t operation_age_ms;
};

// Values of `errno.h` and `iox_stat.h` of the IOP. `Monitor.c` checks them with static assertions.
#define MONITOR_ERROR_NO_ENTRY 2
#define MONITOR_ERROR_NO_DEVICE_ADDRESS 6
#define MONITOR_ERROR_NO_DEVICE 19
#define MONITOR_ERROR_NO_FORMAT 47

// The card driver of a real console gives this result for a port that has no card.
#define MONITOR_ERROR_NO_CARD 11
#define MONITOR_MODE_CARD_TYPE_MASK 0x0038u
#define MONITOR_MODE_CARD_DIRECTORY 0x0020u

// The result of a probe that takes no file handle. `MONITOR_PROBE_UNKNOWN` is not an observation of the media.
enum monitor_probe
{
    MONITOR_PROBE_PRESENT = 0,
    MONITOR_PROBE_MISSING,
    MONITOR_PROBE_UNKNOWN
};

// Sorts the status of a `getstat` call on the root of a memory card. A status of 0 or "no entry" means that a card
// that works answered. Only the codes of a missing or unformatted card mean that the media is not there. Any other
// code, for example "no free handle", does not tell anything about the card.
int monitor_classify_card_status(int status);

// The mode of an entry in the layout of the ROM ioman. iomanX gives the entries of its own devices in this layout too.
int monitor_is_directory_mode(unsigned int mode);

// `type` is a result of `sceCdGetDiskType`. A negative result is a failed request and counts as spinning: the state
// stays as it is. A readable disc has a file system that the driver "cdfs" can read.
enum monitor_disc_class monitor_classify_disc(int type);

// The media mode of a readable disc type. The drive refuses reads of a disc that does not match the media mode.
int monitor_disc_media_mode(int type);

// The drive can report another type for one poll while a disc spins up. The monitor acts on a type only after the
// same type in this many polls in a row.
#define MONITOR_DISC_STEADY_POLLS 4u

struct monitor_disc_watch
{
    int type;
    unsigned int repeats;
};

// Counts the polls in a row that give the same `type`. Returns 1 if the type is steady. A negative type is a failed
// request and does not change the count.
int monitor_watch_disc(struct monitor_disc_watch* watch, int type);

// After the last mount attempt fails, the monitor waits this many polls and then tries again. A disc that the drive
// still settles stays out of the list only for this time.
#define MONITOR_DISC_RETRY_POLLS 12u

// The types of a disc that must have a SYSTEM.CNF with a boot line.
int monitor_disc_needs_boot_file(int type);

// Returns 1 if the start of SYSTEM.CNF in `text` has a boot line ("BOOT2" or "BOOT"). `size` is the number of bytes.
int monitor_has_boot_line(const char* text, unsigned int size);

// Returns 1 if a request that is `elapsed_ticks` old can still start. The unit is a tick of the system clock.
int monitor_is_refresh_open(uint64_t elapsed_ticks);

// The request to read the free space of one card and the answer to it. The RPC thread writes the request fields. The
// card poll thread reads them and writes the other fields. `token` and `phase` go to the slot of the card.
struct monitor_size
{
    volatile uint32_t request_token;
    volatile uint32_t request_ticks_low;
    volatile uint32_t request_ticks_high;
    volatile uint32_t is_pending;
    uint32_t token;
    uint8_t phase;
};

// `now_ticks` is the 64-bit system clock of the IOP.
void monitor_size_accept(struct monitor_size* size, uint32_t token, uint64_t now_ticks);

// Takes the pending request. Returns 1 if the request is still open. Then `token` is the token of the request and
// `phase` is `MONITOR_SIZE_IDLE`. Returns 0 if no request is pending or if its window ended. Then `token` and `phase`
// do not change, and the EE does not wait for the request.
int monitor_size_take(struct monitor_size* size, uint64_t now_ticks);

void monitor_size_start(struct monitor_size* size);

void monitor_size_finish(struct monitor_size* size);

// The free space in KiB. A cluster of a PS2 card is 1 KiB. Returns `MONITOR_FREE_UNKNOWN` if the card is not a PS2 card
// or if `free_clusters` is an error code.
uint32_t monitor_free_kib(int card_type, int free_clusters);

// The free space that stays after an observation. Only a card that opens keeps its free space.
uint32_t monitor_free_after_media(uint8_t media, uint32_t free_kib);

void monitor_machine_init(struct monitor_machine* machine);

// Moves a machine that has not probed yet, or that is absent, to the probing state. Returns 1 if the state changed.
int monitor_machine_begin_probe(struct monitor_machine* machine);

// Returns 1 if the state or the generation changed.
int monitor_machine_observe(struct monitor_machine* machine, const struct monitor_observation* observation);
