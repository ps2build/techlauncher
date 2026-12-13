#include "DeviceState.h"

void monitor_machine_init(struct monitor_machine* const machine)
{
    machine->state = MONITOR_STATE_ABSENT;
    machine->has_probed = 0;
    machine->generation = 0;
    machine->mount_attempts = 0;
}

int monitor_machine_begin_probe(struct monitor_machine* const machine)
{
    if (machine->has_probed || machine->state != MONITOR_STATE_ABSENT) return 0;

    machine->state = MONITOR_STATE_PROBING;
    return 1;
}

static uint8_t next_state(struct monitor_machine* const machine, const struct monitor_observation* const observation)
{
    const uint8_t previous = machine->state;
    const int had_media = previous == MONITOR_STATE_MOUNTING || previous == MONITOR_STATE_READY ||
                          previous == MONITOR_STATE_SLOW || previous == MONITOR_STATE_UNRESPONSIVE;

    if (observation->media == MONITOR_MEDIA_NONE)
    {
        machine->mount_attempts = 0;
        return had_media ? MONITOR_STATE_REMOVED : MONITOR_STATE_ABSENT;
    }

    if (observation->media == MONITOR_MEDIA_DETECTED)
    {
        if (machine->mount_attempts >= MONITOR_MOUNT_ATTEMPT_LIMIT) return MONITOR_STATE_ABSENT;

        machine->mount_attempts++;
        return MONITOR_STATE_MOUNTING;
    }

    machine->mount_attempts = 0;
    if (observation->operation_age_ms >= MONITOR_UNRESPONSIVE_MS) return MONITOR_STATE_UNRESPONSIVE;
    if (observation->operation_age_ms >= MONITOR_SLOW_MS) return MONITOR_STATE_SLOW;

    return MONITOR_STATE_READY;
}

static int is_online(const uint8_t state)
{
    return state == MONITOR_STATE_READY || state == MONITOR_STATE_SLOW || state == MONITOR_STATE_UNRESPONSIVE;
}

int monitor_machine_observe(struct monitor_machine* const machine, const struct monitor_observation* const observation)
{
    const uint8_t previous = machine->state;
    const uint8_t state = next_state(machine, observation);

    machine->has_probed = 1;
    machine->state = state;

    if (is_online(state) != is_online(previous)) machine->generation++;

    return state != previous || is_online(state) != is_online(previous);
}
