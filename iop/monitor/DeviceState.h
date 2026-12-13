#pragma once

#include "Protocol.h"

#define MONITOR_SLOW_MS 2000u
#define MONITOR_UNRESPONSIVE_MS 8000u
#define MONITOR_MOUNT_ATTEMPT_LIMIT 5u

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

void monitor_machine_init(struct monitor_machine* machine);

// Moves a machine that has not probed yet, or that is absent, to the probing state. Returns 1 if the state changed.
int monitor_machine_begin_probe(struct monitor_machine* machine);

// Returns 1 if the state or the generation changed.
int monitor_machine_observe(struct monitor_machine* machine, const struct monitor_observation* observation);
