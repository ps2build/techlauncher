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

int monitor_classify_card_status(const int status)
{
    if (status >= 0 || status == -MONITOR_ERROR_NO_ENTRY) return MONITOR_PROBE_PRESENT;

    const int is_missing = status == -MONITOR_ERROR_NO_DEVICE_ADDRESS || status == -MONITOR_ERROR_NO_DEVICE ||
                           status == -MONITOR_ERROR_NO_FORMAT || status == -MONITOR_ERROR_NO_CARD;

    return is_missing ? MONITOR_PROBE_MISSING : MONITOR_PROBE_UNKNOWN;
}

int monitor_is_directory_mode(const unsigned int mode)
{
    return (mode & MONITOR_MODE_CARD_DIRECTORY) != 0;
}

enum monitor_disc_class monitor_classify_disc(const int type)
{
    if (type == MONITOR_DISC_NONE) return MONITOR_DISC_EMPTY;
    if (type < 0 || (type >= MONITOR_DISC_DETECTING && type <= MONITOR_DISC_DETECTING_DVD_DUAL))
        return MONITOR_DISC_SPINNING;

    const int is_game = type >= MONITOR_DISC_PS1_CD && type <= MONITOR_DISC_PS2_DVD;
    return is_game || type == MONITOR_DISC_DVD_VIDEO ? MONITOR_DISC_READABLE : MONITOR_DISC_OTHER;
}

int monitor_disc_media_mode(const int type)
{
    return type == MONITOR_DISC_PS2_DVD || type == MONITOR_DISC_DVD_VIDEO ? MONITOR_MEDIA_MODE_DVD
                                                                           : MONITOR_MEDIA_MODE_CD;
}

int monitor_watch_disc(struct monitor_disc_watch* const watch, const int type)
{
    if (type < 0) return 0;

    if (type != watch->type)
    {
        watch->type = type;
        watch->repeats = 0;
    }

    if (watch->repeats < MONITOR_DISC_STEADY_POLLS) watch->repeats++;

    return watch->repeats >= MONITOR_DISC_STEADY_POLLS;
}

int monitor_disc_needs_boot_file(const int type)
{
    return type == MONITOR_DISC_PS2_CD || type == MONITOR_DISC_PS2_CD_AUDIO || type == MONITOR_DISC_PS2_DVD;
}

int monitor_has_boot_line(const char* const text, const unsigned int size)
{
    for (unsigned int i = 0; i + 4 <= size; i++)
    {
        if (text[i] == 'B' && text[i + 1] == 'O' && text[i + 2] == 'O' && text[i + 3] == 'T') return 1;
    }

    return 0;
}

int monitor_is_refresh_open(const uint64_t elapsed_ticks)
{
    return elapsed_ticks < (uint64_t)MONITOR_REFRESH_WINDOW_MS * MONITOR_TICKS_PER_MS;
}

uint32_t monitor_free_kib(const int card_type, const int free_clusters)
{
    if (card_type != MONITOR_CARD_TYPE_PS2 || free_clusters < 0) return MONITOR_FREE_UNKNOWN;

    return (uint32_t)free_clusters;
}

uint32_t monitor_free_after_media(const uint8_t media, const uint32_t free_kib)
{
    return media == MONITOR_MEDIA_OPENABLE ? free_kib : MONITOR_FREE_UNKNOWN;
}

void monitor_size_accept(struct monitor_size* const size, const uint32_t token, const uint64_t now_ticks)
{
    size->request_token = token;
    size->request_ticks_low = (uint32_t)now_ticks;
    size->request_ticks_high = (uint32_t)(now_ticks >> 32);
    size->is_pending = 1;
}

int monitor_size_take(struct monitor_size* const size, const uint64_t now_ticks)
{
    if (!size->is_pending) return 0;

    size->is_pending = 0;

    const uint32_t token = size->request_token;
    const uint64_t request_ticks = ((uint64_t)size->request_ticks_high << 32) | size->request_ticks_low;
    if (!monitor_is_refresh_open(now_ticks - request_ticks)) return 0;

    size->token = token;
    size->phase = MONITOR_SIZE_IDLE;
    return 1;
}

void monitor_size_start(struct monitor_size* const size)
{
    size->phase = MONITOR_SIZE_STARTED;
}

void monitor_size_finish(struct monitor_size* const size)
{
    size->phase = MONITOR_SIZE_DONE;
}
