#pragma once

#include "Protocol.h"

#define MONITOR_SLOW_MS 2000u
#define MONITOR_UNRESPONSIVE_MS 8000u
#define MONITOR_MOUNT_ATTEMPT_LIMIT 5u
#define MONITOR_REFRESH_WINDOW_MS 1000u

// The first read of the free space of the USB volume can scan the whole FAT. It starts only after the volume was ready
// and without operation for this time.
#define MONITOR_FIRST_READ_IDLE_MS 2000u

// The USB poll thread does not call "mass:" before the driver adds the device. It calls the device after this time
// also if the driver did not add it.
#define MONITOR_USB_REGISTER_WAIT_MS 10000u

// The value of `attempted_generation` for a volume that had no first read.
#define MONITOR_NO_GENERATION 0xFFFFFFFFu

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
#define MONITOR_MODE_USB_TYPE_MASK 0xF000u
#define MONITOR_MODE_USB_DIRECTORY 0x1000u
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

// The mode of a card entry and the mode of a mass storage entry have different layouts.
int monitor_is_directory_mode(int is_usb, unsigned int mode);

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

// The free space in KiB of a size in bytes. `result` is the result of the device call that wrote `bytes`. Returns
// `MONITOR_FREE_UNKNOWN` if `result` is negative. A size that does not fit is `MONITOR_FREE_UNKNOWN` minus 1.
uint32_t monitor_kib_of_bytes(int result, uint64_t bytes);

// The free space that stays after an observation. Only a card that opens keeps its free space.
uint32_t monitor_free_after_media(uint8_t media, uint32_t free_kib);

void monitor_machine_init(struct monitor_machine* machine);

// Moves a machine that has not probed yet, or that is absent, to the probing state. Returns 1 if the state changed.
int monitor_machine_begin_probe(struct monitor_machine* machine);

// Returns 1 if the state or the generation changed.
int monitor_machine_observe(struct monitor_machine* machine, const struct monitor_observation* observation);

// Returns 1 if the poll thread must start the first read of the free space of the USB volume now. The volume must be
// ready, the free space must be unknown, the read must not have run for this `generation` of the volume, and the
// volume must have had no operation for `MONITOR_FIRST_READ_IDLE_MS`.
int monitor_is_first_read_due(uint8_t state, uint32_t free_kib, uint32_t attempted_generation, uint16_t generation,
                              uint32_t idle_ms);

// Returns 1 if the answer to a request of the EE can read the free space of the USB volume. The volume must be ready
// without operation, and the free space must be known: a request never starts the first read, because the first read
// can scan the whole FAT.
int monitor_may_read_for_request(uint8_t state, int is_busy, uint32_t free_kib);

// Returns 1 if the poll thread can call "mass:". `is_registered` is 1 if the driver added the device.
int monitor_may_probe_usb(int is_registered, uint32_t elapsed_ms);
