#include "irx_imports.h"

#include "BatchPack.h"
#include "CardSpace.h"
#include "DeviceState.h"
#include "Protocol.h"

#include <errno.h>
#include <string.h>

_Static_assert(MONITOR_ERROR_NO_ENTRY == ENOENT, "ENOENT");
_Static_assert(MONITOR_ERROR_NO_DEVICE_ADDRESS == ENXIO, "ENXIO");
_Static_assert(MONITOR_ERROR_NO_DEVICE == ENODEV, "ENODEV");
_Static_assert(MONITOR_ERROR_NO_FORMAT == EFORMAT, "EFORMAT");
_Static_assert(MONITOR_MODE_CARD_TYPE_MASK == FIO_SO_IFMT, "FIO_SO_IFMT");
_Static_assert(MONITOR_MODE_CARD_DIRECTORY == FIO_SO_IFDIR, "FIO_SO_IFDIR");
_Static_assert(MONITOR_DISC_DETECTING == SCECdDETCT, "SCECdDETCT");
_Static_assert(MONITOR_DISC_DETECTING_DVD_DUAL == SCECdDETCTDVDD, "SCECdDETCTDVDD");
_Static_assert(MONITOR_DISC_PS1_CD == SCECdPSCD, "SCECdPSCD");
_Static_assert(MONITOR_DISC_PS2_DVD == SCECdPS2DVD, "SCECdPS2DVD");
_Static_assert(MONITOR_DISC_DVD_VIDEO == SCECdDVDV, "SCECdDVDV");
_Static_assert(MONITOR_MEDIA_MODE_CD == SCECdMmodeCd, "SCECdMmodeCd");
_Static_assert(MONITOR_MEDIA_MODE_DVD == SCECdMmodeDvd, "SCECdMmodeDvd");

IRX_ID("launcher_monitor", 1, 1);

// Below the main thread of the pad driver (46), so that the pad gets its data in each frame.
#define THREAD_PRIORITY 48
#define STACK_BYTES 0x2000
#define POLL_MICROSECONDS 250000u
#define CARD_POLL_TICKS 4u
#define USB_PROBE_TICKS 8u
#define BATCH_ENTRY_LIMIT 64u

struct device
{
    struct monitor_machine machine;
    const char* root;
    uint32_t free_kib;
    uint32_t latency_ms;

    // Only the card poll thread reads the free space of a card, in the same thread as the presence probe, thus the two
    // never run together.
    struct monitor_size size;
};

struct listed_entry
{
    char name[256];
    uint32_t size;
    uint32_t mode;
    uint8_t mtime[8];
};

struct list_cursor
{
    int fd;
    uint32_t generation;
    uint32_t position;
    int has_pending;
    char path[MONITOR_PATH_BYTES];
    struct listed_entry pending;
};

#define NO_DEVICE 0xFFFFFFFFu

struct server
{
    uint32_t id;
    SifRpcDataQueue_t queue;
    SifRpcServerData_t data;
    struct monitor_request request __attribute__((aligned(64)));
    struct monitor_batch batch __attribute__((aligned(64)));
    struct list_cursor cursor;
    // iomanX gives the entries of the USB and MMCE drivers to the ROM ioman in its layout. The disc driver uses that
    // layout.
    io_dirent_t raw __attribute__((aligned(64)));
    volatile uint32_t operation_start;
    volatile uint32_t operation_device;
};

static struct device devices[MONITOR_DEVICE_COUNT] = {
    {{0}, "mc0:/", MONITOR_FREE_UNKNOWN, 0, {0}},
    {{0}, "mc1:/", MONITOR_FREE_UNKNOWN, 0, {0}},
    {{0}, "mass:/", MONITOR_FREE_UNKNOWN, 0, {0}},
    {{0}, "mmce0:/", MONITOR_FREE_UNKNOWN, 0, {0}},
    {{0}, "mmce1:/", MONITOR_FREE_UNKNOWN, 0, {0}},
    {{0}, "cdfs:/", MONITOR_FREE_UNKNOWN, 0, {0}},
};

static struct server card_server = {.id = MONITOR_SERVER_CARDS, .operation_device = NO_DEVICE};
static struct server usb_server = {.id = MONITOR_SERVER_USB, .operation_device = NO_DEVICE};

static struct monitor_table table_image __attribute__((aligned(64)));
static volatile uint32_t table_destination = 0;
static int table_lock = -1;
static uint32_t table_sequence = 0;
static volatile uint32_t disc_type = MONITOR_DISC_NONE;

static volatile int usb_connected = 0;


static volatile int card_poll_thread_id = 0;
static volatile int is_card_poll_woken = 0;

static uint32_t now_ticks(void)
{
    iop_sys_clock_t clock;
    GetSystemTime(&clock);
    return clock.lo;
}

static uint64_t now_clock(void)
{
    iop_sys_clock_t clock;
    GetSystemTime(&clock);
    return ((uint64_t)clock.hi << 32) | clock.lo;
}

static uint32_t elapsed_ms(const uint32_t start)
{
    return (now_ticks() - start) / MONITOR_TICKS_PER_MS;
}

static void operation_begin(struct server* const server, const uint32_t device)
{
    server->operation_start = now_ticks();
    server->operation_device = device;
}

static void operation_end(struct server* const server)
{
    server->operation_device = NO_DEVICE;
}

static uint32_t operation_age_ms(const struct server* const server)
{
    return elapsed_ms(server->operation_start);
}

// region Table

// Returns 1 if the table went into the SIF queue.
static int send_table(void)
{
    if (table_destination == 0) return 0;

    SifDmaTransfer_t transfer;
    transfer.src = &table_image;
    transfer.dest = (void*)table_destination;
    transfer.size = sizeof table_image;
    transfer.attr = 0;

    int old_state = 0;
    CpuSuspendIntr(&old_state);
    const int id = sceSifSetDma(&transfer, 1);
    CpuResumeIntr(old_state);

    if (id == 0) return 0;

    for (uint32_t waits = 0; waits < 200 && sceSifDmaStat(id) >= 0; waits++) DelayThread(100);

    return 1;
}

static void fill_slot(const uint32_t index)
{
    const struct device* const device = &devices[index];
    struct monitor_slot* const slot = &table_image.slots[index];

    slot->state = device->machine.state;
    slot->size_phase = device->size.phase;
    slot->generation = device->machine.generation;
    slot->free_kib = device->free_kib;
    slot->latency_ms = device->latency_ms;
    slot->size_token = device->size.token;
}

// The DMA reads the table from the first word to the last word, and can still read an earlier image. The tail changes
// before the fields and the head after them, thus a table that the DMA reads during a change has a head that is not
// the tail.
static int publish_device(const uint32_t index)
{
    WaitSema(table_lock);

    table_sequence++;
    table_image.sequence_tail = table_sequence;
    __asm__ volatile("" ::: "memory");
    fill_slot(index);
    table_image.disc_type = disc_type;
    __asm__ volatile("" ::: "memory");
    table_image.sequence_head = table_sequence;
    const int is_queued = send_table();

    SignalSema(table_lock);

    return is_queued;
}

static void bind_table(const uint32_t destination)
{
    table_destination = destination;

    for (uint32_t i = 0; i < MONITOR_DEVICE_COUNT; i++) publish_device(i);
}

// endregion

// region Probing

static uint8_t probe_root(const char* const root)
{
    const int fd = dopen(root, 0);
    if (fd < 0) return 0;

    dclose(fd);
    return 1;
}

// A status request takes no file handle of the card driver. The driver has 3 handles for both cards, and file
// operations of the EE can hold all of them.
static uint32_t disc_retry_polls = 0;

static void set_disc_type(const int type)
{
    if (type < 0 || disc_type == (uint32_t)type) return;

    disc_type = (uint32_t)type;
    devices[MONITOR_DEVICE_DISC].machine.mount_attempts = 0;
    disc_retry_polls = 0;
    publish_device(MONITOR_DEVICE_DISC);
}

static int probe_card(const char* const root)
{
    io_stat_t details __attribute__((aligned(64)));

    return monitor_classify_card_status(getstat(root, &details));
}

static void apply_observation(const uint32_t index, const uint8_t media, const uint32_t age)
{
    struct monitor_observation observation;
    observation.media = media;
    observation.operation_age_ms = age;

    struct device* const device = &devices[index];
    device->free_kib = monitor_free_after_media(media, device->free_kib);

    if (monitor_machine_observe(&device->machine, &observation)) publish_device(index);
}

static void begin_probe(const uint32_t index)
{
    if (monitor_machine_begin_probe(&devices[index].machine)) publish_device(index);
}

// Returns 1 if the probe found the card.
static int poll_card(const uint32_t port, const uint32_t busy_device, const uint32_t age)
{
    if (busy_device == port)
    {
        apply_observation(port, MONITOR_MEDIA_OPENABLE, age);
        return 0;
    }

    if (busy_device != NO_DEVICE) return 0;

    begin_probe(port);

    const int probe = probe_card(devices[port].root);
    if (probe == MONITOR_PROBE_UNKNOWN) return 0;

    apply_observation(port, probe == MONITOR_PROBE_PRESENT ? MONITOR_MEDIA_OPENABLE : MONITOR_MEDIA_NONE, 0);
    return probe == MONITOR_PROBE_PRESENT;
}

static int is_online_state(const uint8_t state)
{
    return state == MONITOR_STATE_READY || state == MONITOR_STATE_SLOW || state == MONITOR_STATE_UNRESPONSIVE;
}

// The MMCE driver keeps its port in a global value, thus only one thread may call it. The EE worker, which does the
// file operations on the MMCE, asks for the probe with `MONITOR_COMMAND_PROBE_MMCE`.
static void poll_mmce(const uint32_t port, const uint32_t busy_device, const uint32_t age)
{
    const uint32_t index = MONITOR_DEVICE_MMCE_1 + port;

    // A probe also makes the MMCE the busy device, but the probe gives the observation itself.
    if (busy_device == index)
    {
        if (is_online_state(devices[index].machine.state)) apply_observation(index, MONITOR_MEDIA_OPENABLE, age);
        return;
    }

    if (!is_online_state(devices[port].machine.state)) apply_observation(index, MONITOR_MEDIA_NONE, 0);
}

// The poll thread calls this function right after the probe of the card. A request that is not open is dropped
// without an answer. The EE does not wait for it. The EE does no card operation between the start and the end of the
// query. The listings of the RPC thread wait for the EE.
static void answer_refresh(const uint32_t port, const int is_present)
{
    struct device* const device = &devices[port];
    if (!monitor_size_take(&device->size, now_clock())) return;

    const int is_query = is_present && device->machine.state == MONITOR_STATE_READY;
    if (is_query)
    {
        monitor_size_start(&device->size);

        if (publish_device(port)) device->free_kib = card_space_read(port);
    }

    monitor_size_finish(&device->size);
    publish_device(port);
}

static unsigned int wake_thread_alarm(void* const thread)
{
    iWakeupThread((int)thread);
    return 0;
}

// Returns 1 if the time of one tick ended. Returns 0 if a request woke the thread. A wake-up that arrives while the
// thread runs stays counted, thus the thread does not sleep after it.
static int sleep_until_tick_or_request(void)
{
    iop_sys_clock_t interval;
    USec2SysClock(POLL_MICROSECONDS, &interval);

    const int thread = card_poll_thread_id;
    if (SetAlarm(&interval, wake_thread_alarm, (void*)thread) < 0)
    {
        DelayThread(POLL_MICROSECONDS);
        return 1;
    }

    SleepThread();
    CancelAlarm(wake_thread_alarm, (void*)thread);

    const int is_request = is_card_poll_woken;
    is_card_poll_woken = 0;

    return !is_request;
}

static void card_poll_thread_main(void* const argument)
{
    (void)argument;

    card_poll_thread_id = GetThreadId();

    for (uint32_t tick = 0;;)
    {
        for (uint32_t port = 0; port < 2; port++)
        {
            const uint32_t busy_device = card_server.operation_device;
            const uint32_t age = busy_device == NO_DEVICE ? 0 : operation_age_ms(&card_server);
            const int is_requested = devices[port].size.is_pending;
            const int is_due = tick % CARD_POLL_TICKS == 0 || is_requested;
            int is_present = 0;

            const int is_polled = busy_device == port || (is_due && busy_device == NO_DEVICE);

            if (is_polled) is_present = poll_card(port, busy_device, age);
            if (is_requested) answer_refresh(port, is_present);
        }

        for (uint32_t port = 0; port < 2; port++)
        {
            const uint32_t busy_device = card_server.operation_device;
            const uint32_t age = busy_device == NO_DEVICE ? 0 : operation_age_ms(&card_server);

            if (busy_device == MONITOR_DEVICE_MMCE_1 + port || tick % CARD_POLL_TICKS == 0)
                poll_mmce(port, busy_device, age);
        }

        tick += sleep_until_tick_or_request();
    }
}

static void usb_callback(const int event)
{
    usb_connected = event;
}

static uint8_t usb_media(void)
{
    if (probe_root(devices[MONITOR_DEVICE_USB].root)) return MONITOR_MEDIA_OPENABLE;

    return usb_connected ? MONITOR_MEDIA_DETECTED : MONITOR_MEDIA_NONE;
}

static void usb_poll_thread(void* const argument)
{
    (void)argument;

    for (uint32_t tick = 0;; tick++)
    {
        const int is_busy = usb_server.operation_device == MONITOR_DEVICE_USB;
        const uint32_t age = is_busy ? operation_age_ms(&usb_server) : 0;
        const int is_connecting = devices[MONITOR_DEVICE_USB].machine.state == MONITOR_STATE_MOUNTING;
        const int is_due = tick % USB_PROBE_TICKS == 0 || is_connecting || usb_connected != 0;

        if (is_busy)
        {
            apply_observation(MONITOR_DEVICE_USB, MONITOR_MEDIA_OPENABLE, age);
        }
        else if (is_due)
        {
            begin_probe(MONITOR_DEVICE_USB);
            apply_observation(MONITOR_DEVICE_USB, usb_media(), 0);
        }

        DelayThread(POLL_MICROSECONDS);
    }
}

// The disc has its own thread because a read of the driver "cdfs" can take seconds while the drive spins up. The
// disc listings use the USB server. Only the driver "cdfs" checks the tray: the check clears a flag of the drive that
// the driver needs.
static struct monitor_disc_watch disc_watch = {MONITOR_DISC_NONE, 0};

// The steps of the disc probe for the screen: step, type and ready result, root entries, SYSTEM.CNF bytes, drive error.
static uint32_t disc_trace[5];

static void trace_step(const uint32_t step)
{
    disc_trace[0] = step;
}

static void publish_trace(void)
{
    disc_trace[4] = (uint32_t)sceCdGetError();
    for (uint32_t i = 0; i < 5; i++) table_image.reserved[i] = disc_trace[i];
    publish_device(MONITOR_DEVICE_DISC);
}

#define DISC_TEXT_BYTES 64u
#define DISC_NAME_BYTES 64u

// Lists the disc root. `other` gets the name of a file that is not SYSTEM.CNF and not empty, or an empty name.
// Returns the number of entries, or -1 if the root does not open.
static int list_disc_root(char* const other)
{
    const int fd = dopen(devices[MONITOR_DEVICE_DISC].root, 0);
    if (fd < 0) return -1;

    io_dirent_t entry __attribute__((aligned(64)));
    int count = 0;
    other[0] = '\0';

    while (other[0] == '\0' && dread(fd, &entry) > 0)
    {
        count++;

        const int is_file = (entry.stat.mode & FIO_SO_IFMT) == FIO_SO_IFREG && entry.stat.size > 0;
        if (!is_file || strncmp(entry.name, "SYSTEM.CNF", 10) == 0 || strlen(entry.name) >= DISC_NAME_BYTES) continue;

        strcpy(other, entry.name);
    }

    dclose(fd);
    return count;
}

// Reads the start of a disc file into `text`. Returns the number of bytes, or -1 if the file does not open.
static int read_disc_start(const char* const name, char* const text, const uint32_t size)
{
    char path[DISC_NAME_BYTES + 8];
    strcpy(path, devices[MONITOR_DEVICE_DISC].root);
    strcat(path, name);

    const int fd = open(path, O_RDONLY);
    if (fd < 0) return -1;

    const int count = read(fd, text, (int)size);
    close(fd);
    return count;
}

// cdfs keeps the last sector that a file read asked for, also if the read failed, and gives it again to the next read
// of that sector. A read of another file replaces it.
static void drop_disc_sector(const char* const other)
{
    char byte[1];

    if (other[0] != '\0') (void)read_disc_start(other, byte, sizeof(byte));
}

// A disc opens if its root lists and, for a PS2 disc, SYSTEM.CNF has a boot line.
static uint8_t probe_disc(const int type)
{
    char other[DISC_NAME_BYTES];
    const int entries = list_disc_root(other);
    disc_trace[2] = (uint32_t)entries;
    disc_trace[3] = (uint32_t)-9;
    if (entries <= 0) return MONITOR_MEDIA_DETECTED;

    if (!monitor_disc_needs_boot_file(type)) return MONITOR_MEDIA_OPENABLE;

    char text[DISC_TEXT_BYTES] __attribute__((aligned(64)));
    const int count = read_disc_start("SYSTEM.CNF", text, sizeof(text));
    disc_trace[3] = (uint32_t)count;
    if (count > 0 && monitor_has_boot_line(text, (unsigned int)count)) return MONITOR_MEDIA_OPENABLE;

    drop_disc_sector(other);
    if (devices[MONITOR_DEVICE_DISC].machine.mount_attempts == 0)
        printf("launcher_monitor: disc type 0x%x has no readable SYSTEM.CNF (%d)\n", type, count);

    return MONITOR_MEDIA_DETECTED;
}

// Returns 1 if the monitor can try to mount the disc. After the last attempt, it waits `MONITOR_DISC_RETRY_POLLS`
// polls and then starts the count of attempts again.
static int is_disc_attempt_due(struct device* const disc)
{
    if (disc->machine.mount_attempts < MONITOR_MOUNT_ATTEMPT_LIMIT) return 1;

    if (disc->machine.state == MONITOR_STATE_MOUNTING)
    {
        apply_observation(MONITOR_DEVICE_DISC, MONITOR_MEDIA_DETECTED, 0);
        return 0;
    }

    if (disc_retry_polls < MONITOR_DISC_RETRY_POLLS)
    {
        disc_retry_polls++;
        return 0;
    }

    disc_retry_polls = 0;
    disc->machine.mount_attempts = 0;
    return 1;
}

static void poll_disc(void)
{
    struct device* const disc = &devices[MONITOR_DEVICE_DISC];

    if (usb_server.operation_device == MONITOR_DEVICE_DISC)
    {
        apply_observation(MONITOR_DEVICE_DISC, MONITOR_MEDIA_OPENABLE, operation_age_ms(&usb_server));
        return;
    }

    const int type = sceCdGetDiskType();
    disc_trace[1] = (disc_trace[1] & 0xFF00u) | ((uint32_t)type & 0xFFu);
    trace_step(1);
    if (!monitor_watch_disc(&disc_watch, type)) return;

    set_disc_type(type);

    const enum monitor_disc_class disc_class = monitor_classify_disc(type);
    trace_step(2);
    if (disc_class == MONITOR_DISC_SPINNING) return;

    trace_step(3);

    if (disc_class != MONITOR_DISC_READABLE)
    {
        apply_observation(MONITOR_DEVICE_DISC, MONITOR_MEDIA_NONE, 0);
        return;
    }

    trace_step(8);
    if (is_online_state(disc->machine.state))
    {
        apply_observation(MONITOR_DEVICE_DISC, MONITOR_MEDIA_OPENABLE, 0);
        return;
    }

    // A disc that does not open after the last attempt is absent until the next round of attempts.
    trace_step(4);
    if (!is_disc_attempt_due(disc)) return;

    const int ready = sceCdDiskReady(1);
    disc_trace[1] = ((uint32_t)type & 0xFFu) | (((uint32_t)ready & 0xFFu) << 8);
    trace_step(5);
    if (ready != SCECdComplete) return;

    sceCdMmode(monitor_disc_media_mode(type));
    begin_probe(MONITOR_DEVICE_DISC);
    trace_step(6);
    publish_trace();
    const uint8_t media = probe_disc(type);
    trace_step(media == MONITOR_MEDIA_OPENABLE ? 8 : 7);

    // cdfs fails a read at once if the type changes during the read. Such a probe does not count as an attempt.
    if (sceCdGetDiskType() != type) return;

    apply_observation(MONITOR_DEVICE_DISC, media, 0);
}

static void disc_poll_thread(void* const argument)
{
    (void)argument;

    for (;;)
    {
        poll_disc();
        publish_trace();
        DelayThread(POLL_MICROSECONDS);
    }
}

// endregion

// region Listing

// The mtime layout of both stat structures is the same: byte 2 is the minute, byte 3 is the hour, byte 4 is the day,
// byte 5 is the month, bytes 6 and 7 are the year. A memory card stores the time of the console clock, which is Japan
// time. The EE converts it. A mass storage entry has the local time of the volume.
static void decode_entry(const struct server* const server, struct listed_entry* const entry)
{
    const io_dirent_t* const raw = &server->raw;

    strncpy(entry->name, raw->name, sizeof entry->name - 1);
    entry->name[sizeof entry->name - 1] = 0;
    entry->size = raw->stat.size;
    entry->mode = raw->stat.mode;
    memcpy(entry->mtime, raw->stat.mtime, sizeof entry->mtime);

    // The driver "cdfs" does not set the time of an entry.
    if (server->request.device == MONITOR_DEVICE_DISC) memset(entry->mtime, 0, sizeof entry->mtime);
}

static void fill_fields(const struct listed_entry* const entry, struct monitor_entry_fields* const fields)
{
    fields->name = entry->name;
    fields->size = entry->size;
    fields->is_directory = monitor_is_directory_mode(entry->mode) ? 1 : 0;
    fields->day = entry->mtime[4];
    fields->hour = entry->mtime[3];
    fields->minute = entry->mtime[2];
    fields->month = entry->mtime[5];
    fields->year = (uint16_t)(entry->mtime[6] | (entry->mtime[7] << 8));
}

static int is_navigation_name(const char* const name)
{
    return strcmp(name, ".") == 0 || strcmp(name, "..") == 0;
}

static void close_cursor(struct list_cursor* const cursor)
{
    if (cursor->fd >= 0) dclose(cursor->fd);

    cursor->fd = -1;
    cursor->has_pending = 0;
}

static int cursor_matches(const struct list_cursor* const cursor, const struct monitor_request* const request)
{
    return cursor->fd >= 0 && cursor->generation == request->generation && cursor->position == request->cursor &&
           strcmp(cursor->path, request->path) == 0;
}

// Returns 1 if the next listed entry is in `item`. Returns 0 at the end of the folder.
static int read_next(struct server* const server, struct list_cursor* const cursor, struct listed_entry* const item)
{
    if (cursor->has_pending)
    {
        memcpy(item, &cursor->pending, sizeof *item);
        cursor->has_pending = 0;
        return 1;
    }

    for (;;)
    {
        operation_begin(server, server->request.device);
        const int result = dread(cursor->fd, &server->raw);
        operation_end(server);

        if (result <= 0) return 0;

        decode_entry(server, item);
        if (!is_navigation_name(item->name)) return 1;
    }
}

static int open_cursor(struct server* const server, struct list_cursor* const cursor,
                       const struct monitor_request* const request)
{
    close_cursor(cursor);

    operation_begin(server, request->device);
    cursor->fd = dopen(request->path, 0);
    operation_end(server);
    if (cursor->fd < 0) return 0;

    cursor->generation = request->generation;
    cursor->position = 0;
    strncpy(cursor->path, request->path, MONITOR_PATH_BYTES - 1);
    cursor->path[MONITOR_PATH_BYTES - 1] = 0;

    struct listed_entry skipped;
    while (cursor->position < request->cursor)
    {
        if (!read_next(server, cursor, &skipped)) break;

        cursor->position++;
    }

    return 1;
}

static void fill_batch(struct server* const server, struct list_cursor* const cursor)
{
    struct monitor_batch* const batch = &server->batch;
    struct listed_entry item;

    while (batch->count < BATCH_ENTRY_LIMIT)
    {
        if (!read_next(server, cursor, &item))
        {
            batch->is_last = 1;
            return;
        }

        struct monitor_entry_fields fields;
        fill_fields(&item, &fields);

        if (!monitor_batch_add(batch, &fields))
        {
            memcpy(&cursor->pending, &item, sizeof item);
            cursor->has_pending = 1;
            return;
        }

        cursor->position++;
    }
}

static void list_folder(struct server* const server)
{
    const struct monitor_request* const request = &server->request;
    struct list_cursor* const cursor = &server->cursor;
    struct monitor_batch* const batch = &server->batch;

    monitor_batch_begin(batch, request->generation, request->cursor);

    if (!cursor_matches(cursor, request) && !open_cursor(server, cursor, request))
    {
        batch->status = MONITOR_STATUS_OPEN_FAILED;
        batch->is_last = 1;
        return;
    }

    fill_batch(server, cursor);
    batch->next_cursor = cursor->position;

    if (batch->is_last) close_cursor(cursor);
}

// endregion

// region Rpc

static void request_refresh(const uint32_t device, const uint32_t token)
{
    if (device >= MONITOR_DEVICE_USB) return;

    monitor_size_accept(&devices[device].size, token, now_clock());

    is_card_poll_woken = 1;
    if (card_poll_thread_id > 0) WakeupThread(card_poll_thread_id);
}

static void probe_mmce(struct server* const server, const uint32_t index)
{
    if (index != MONITOR_DEVICE_MMCE_1 && index != MONITOR_DEVICE_MMCE_2) return;
    if (is_online_state(devices[index].machine.state)) return;

    if (!is_online_state(devices[index - MONITOR_DEVICE_MMCE_1].machine.state))
    {
        apply_observation(index, MONITOR_MEDIA_NONE, 0);
        return;
    }

    operation_begin(server, index);
    begin_probe(index);
    const int is_openable = probe_root(devices[index].root);
    operation_end(server);

    apply_observation(index, is_openable ? MONITOR_MEDIA_OPENABLE : MONITOR_MEDIA_NONE, 0);
}

static void* serve(const int command, void* const data, const int size)
{
    (void)command;
    (void)size;

    struct server* const server = (struct server*)((char*)data - offsetof(struct server, request));
    const struct monitor_request* const request = &server->request;

    if (request->command == MONITOR_COMMAND_BIND_TABLE)
    {
        bind_table(request->table_address);
        monitor_batch_begin(&server->batch, 0, 0);
        server->batch.is_last = 1;
    }
    else if (request->command == MONITOR_COMMAND_CLOSE)
    {
        close_cursor(&server->cursor);
        monitor_batch_begin(&server->batch, request->generation, 0);
        server->batch.is_last = 1;
    }
    else if (request->command == MONITOR_COMMAND_REFRESH_SIZE)
    {
        request_refresh(request->device, request->size_token);
        monitor_batch_begin(&server->batch, 0, 0);
        server->batch.is_last = 1;
    }
    else if (request->command == MONITOR_COMMAND_PROBE_MMCE)
    {
        probe_mmce(server, request->device);
        monitor_batch_begin(&server->batch, 0, 0);
        server->batch.is_last = 1;
    }
    else if (request->command == MONITOR_COMMAND_LIST)
    {
        list_folder(server);
    }
    else
    {
        monitor_batch_begin(&server->batch, request->generation, 0);
        server->batch.status = MONITOR_STATUS_BAD_REQUEST;
    }

    return &server->batch;
}

static void rpc_thread(void* const argument)
{
    struct server* const server = argument;

    sceSifInitRpc(0);
    sceSifSetRpcQueue(&server->queue, GetThreadId());
    sceSifRegisterRpc(&server->data, server->id, serve, &server->request, NULL, NULL, &server->queue);
    sceSifRpcLoop(&server->queue);
}

// endregion

static int start_thread(void (*const entry)(void*), void* const argument)
{
    iop_thread_t description;
    description.attr = TH_C;
    description.option = 0;
    description.thread = entry;
    description.stacksize = STACK_BYTES;
    description.priority = THREAD_PRIORITY;

    const int id = CreateThread(&description);
    if (id <= 0) return 0;

    StartThread(id, argument);
    return 1;
}

static int create_lock(void)
{
    iop_sema_t description;
    description.attr = 0;
    description.option = 0;
    description.initial = 1;
    description.max = 1;

    table_lock = CreateSema(&description);
    return table_lock > 0;
}

int _start(const int argc, char* argv[])
{
    (void)argc;
    (void)argv;

    for (uint32_t i = 0; i < MONITOR_DEVICE_COUNT; i++) monitor_machine_init(&devices[i].machine);

    card_server.cursor.fd = -1;
    usb_server.cursor.fd = -1;

    if (!create_lock()) return MODULE_NO_RESIDENT_END;

    if (!card_space_resolve()) printf("launcher_monitor: card free space is not available\n");

    bdm_RegisterCallback(usb_callback);

    const int isStarted = start_thread(rpc_thread, &card_server) && start_thread(rpc_thread, &usb_server) &&
                          start_thread(card_poll_thread_main, NULL) && start_thread(usb_poll_thread, NULL) &&
                          start_thread(disc_poll_thread, NULL);
    if (!isStarted) return MODULE_NO_RESIDENT_END;

    printf("launcher_monitor: started\n");
    return MODULE_RESIDENT_END;
}
