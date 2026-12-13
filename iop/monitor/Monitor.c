#include "irx_imports.h"

#include "BatchPack.h"
#include "CardSpace.h"
#include "DeviceState.h"
#include "Protocol.h"
#include "UsbSpace.h"

#include <errno.h>
#include <string.h>

_Static_assert(MONITOR_ERROR_NO_ENTRY == ENOENT, "ENOENT");
_Static_assert(MONITOR_ERROR_NO_DEVICE_ADDRESS == ENXIO, "ENXIO");
_Static_assert(MONITOR_ERROR_NO_DEVICE == ENODEV, "ENODEV");
_Static_assert(MONITOR_ERROR_NO_FORMAT == EFORMAT, "EFORMAT");
_Static_assert(MONITOR_MODE_USB_TYPE_MASK == FIO_S_IFMT, "FIO_S_IFMT");
_Static_assert(MONITOR_MODE_USB_DIRECTORY == FIO_S_IFDIR, "FIO_S_IFDIR");
_Static_assert(MONITOR_MODE_CARD_TYPE_MASK == FIO_SO_IFMT, "FIO_SO_IFMT");
_Static_assert(MONITOR_MODE_CARD_DIRECTORY == FIO_SO_IFDIR, "FIO_SO_IFDIR");

IRX_ID("launcher_monitor", 1, 1);

#define THREAD_PRIORITY 0x28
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

    // Only the poll thread of the device reads the free space, in the same thread as the presence probe, thus the two
    // never run together.
    struct monitor_size size;
};

// The card driver fills an `io_dirent_t`. The mass storage driver fills an `iox_dirent_t`, which is larger and has the
// name at another offset. The ROM ioman passes the buffer to the driver as is.
union raw_entry
{
    io_dirent_t card;
    iox_dirent_t usb;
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
    int is_usb;
    SifRpcDataQueue_t queue;
    SifRpcServerData_t data;
    struct monitor_request request __attribute__((aligned(64)));
    struct monitor_batch batch __attribute__((aligned(64)));
    struct list_cursor cursor;
    union raw_entry raw __attribute__((aligned(64)));
    volatile uint32_t operation_start;
    volatile uint32_t operation_device;
};

static struct device devices[MONITOR_DEVICE_COUNT] = {
    {{0}, "mc0:/", MONITOR_FREE_UNKNOWN, 0, {0}},
    {{0}, "mc1:/", MONITOR_FREE_UNKNOWN, 0, {0}},
    {{0}, "mass:/", MONITOR_FREE_UNKNOWN, 0, {0}},
};

static struct server card_server = {.id = MONITOR_SERVER_CARDS, .operation_device = NO_DEVICE};
static struct server usb_server = {.id = MONITOR_SERVER_USB, .is_usb = 1, .operation_device = NO_DEVICE};

static struct monitor_table table_image __attribute__((aligned(64)));
static volatile uint32_t table_destination = 0;
static int table_lock = -1;
static uint32_t table_sequence = 0;

static volatile int usb_connected = 0;

// A request wakes the poll thread of the device. `is_woken` is 1 if a request woke the thread.
struct poll_wake
{
    volatile int thread_id;
    volatile int is_woken;
};

static struct poll_wake card_wake;
static struct poll_wake usb_wake;

static uint32_t monitor_start_ticks = 0;
static volatile uint32_t usb_activity_ticks = 0;
static uint32_t usb_attempted_generation = MONITOR_NO_GENERATION;
static int is_usb_probe_open = 0;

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

// The tick is 1/36864 ms and 36864 is 9 times 4096, thus the 64-bit division is a shift and a 32-bit division.
_Static_assert(MONITOR_TICKS_PER_MS == 4096u * 9u, "ticks");

static uint32_t clock_elapsed_ms(const uint64_t start)
{
    return (uint32_t)((now_clock() - start) >> 12) / 9u;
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
    if (server->is_usb) usb_activity_ticks = now_ticks();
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

static int publish_device(const uint32_t index)
{
    WaitSema(table_lock);

    fill_slot(index);
    table_sequence++;
    table_image.sequence_head = table_sequence;
    table_image.sequence_tail = table_sequence;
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

// The poll thread of the card calls this function right after the probe. A request that is not open is dropped without
// an answer. The EE does not wait for it. The EE does no card operation between the start and the end of the query. The
// listings of the RPC thread wait for the EE.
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
static int sleep_until_tick_or_request(struct poll_wake* const wake)
{
    iop_sys_clock_t interval;
    USec2SysClock(POLL_MICROSECONDS, &interval);

    const int thread = wake->thread_id;
    if (SetAlarm(&interval, wake_thread_alarm, (void*)thread) < 0)
    {
        DelayThread(POLL_MICROSECONDS);
        return 1;
    }

    SleepThread();
    CancelAlarm(wake_thread_alarm, (void*)thread);

    const int is_request = wake->is_woken;
    wake->is_woken = 0;

    return !is_request;
}

static void card_poll_thread_main(void* const argument)
{
    (void)argument;

    card_wake.thread_id = GetThreadId();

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

        tick += sleep_until_tick_or_request(&card_wake);
    }
}

static void usb_callback(const int event)
{
    usb_connected = event;
}

static uint8_t usb_media(void)
{
    if (!is_usb_probe_open)
    {
        is_usb_probe_open = monitor_may_probe_usb(usb_space_is_registered(), elapsed_ms(monitor_start_ticks));
        if (!is_usb_probe_open) return MONITOR_MEDIA_NONE;
    }

    if (probe_root(devices[MONITOR_DEVICE_USB].root)) return MONITOR_MEDIA_OPENABLE;

    return usb_connected ? MONITOR_MEDIA_DETECTED : MONITOR_MEDIA_NONE;
}

static uint32_t read_usb_free_kib(void)
{
    const uint64_t start = now_clock();
    const uint32_t kib = usb_space_read();

    printf("launcher_monitor: USB free space %u KiB read in %u ms\n", (unsigned int)kib,
           (unsigned int)clock_elapsed_ms(start));
    return kib;
}

// A request that arrives while a listing runs, or while the volume is not ready, gets the answer at once. The free
// space is not known after such an answer, thus the EE does not use an old figure.
static void answer_usb_request(const int is_busy)
{
    struct device* const device = &devices[MONITOR_DEVICE_USB];
    if (!monitor_size_take(&device->size, now_clock())) return;

    const int is_read = monitor_may_read_for_request(device->machine.state, is_busy, device->free_kib);
    if (is_read)
    {
        monitor_size_start(&device->size);
        publish_device(MONITOR_DEVICE_USB);
    }

    device->free_kib = is_read ? read_usb_free_kib() : MONITOR_FREE_UNKNOWN;

    monitor_size_finish(&device->size);
    publish_device(MONITOR_DEVICE_USB);
}

// The first read can scan the whole FAT while the driver holds its lock. A listing of the EE waits for the scan.
static void read_first_usb_size(void)
{
    struct device* const device = &devices[MONITOR_DEVICE_USB];

    usb_attempted_generation = device->machine.generation;
    device->free_kib = read_usb_free_kib();
    publish_device(MONITOR_DEVICE_USB);
}

static void serve_usb_size(const int is_busy)
{
    struct device* const device = &devices[MONITOR_DEVICE_USB];

    if (is_busy || device->machine.state != MONITOR_STATE_READY) usb_activity_ticks = now_ticks();

    if (device->size.is_pending)
    {
        answer_usb_request(is_busy);
        return;
    }

    if (is_busy) return;

    const uint32_t idle_ms = elapsed_ms(usb_activity_ticks);
    const int is_due = monitor_is_first_read_due(device->machine.state, device->free_kib, usb_attempted_generation,
                                                 device->machine.generation, idle_ms);
    if (is_due) read_first_usb_size();
}

static void probe_usb(const uint32_t tick)
{
    const int is_busy = usb_server.operation_device != NO_DEVICE;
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
}

static void usb_poll_thread(void* const argument)
{
    (void)argument;

    usb_wake.thread_id = GetThreadId();

    for (uint32_t tick = 0, is_tick = 1;; tick += is_tick)
    {
        if (is_tick) probe_usb(tick);

        serve_usb_size(usb_server.operation_device != NO_DEVICE);

        is_tick = (uint32_t)sleep_until_tick_or_request(&usb_wake);
    }
}

// endregion

// region Listing

static const char* name_of(const union raw_entry* const raw, const int is_usb)
{
    return is_usb ? raw->usb.name : raw->card.name;
}

// The mtime layout of both stat structures is the same: byte 2 is the minute, byte 3 is the hour, byte 4 is the day,
// byte 5 is the month, bytes 6 and 7 are the year. A memory card stores the time of the console clock, which is Japan
// time. The EE converts it. A mass storage entry has the local time of the volume.
static void decode_entry(const struct server* const server, struct listed_entry* const entry)
{
    const union raw_entry* const raw = &server->raw;
    const io_stat_t* const card = &raw->card.stat;
    const iox_stat_t* const usb = &raw->usb.stat;

    strncpy(entry->name, name_of(raw, server->is_usb), sizeof entry->name - 1);
    entry->name[sizeof entry->name - 1] = 0;
    entry->size = server->is_usb ? usb->size : card->size;
    entry->mode = server->is_usb ? usb->mode : card->mode;
    memcpy(entry->mtime, server->is_usb ? usb->mtime : card->mtime, sizeof entry->mtime);
}

static void fill_fields(const struct server* const server, const struct listed_entry* const entry,
                        struct monitor_entry_fields* const fields)
{
    fields->name = entry->name;
    fields->size = entry->size;
    fields->is_directory = monitor_is_directory_mode(server->is_usb, entry->mode) ? 1 : 0;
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
        const int result = dread(cursor->fd, &server->raw.card);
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
        fill_fields(server, &item, &fields);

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
    if (device >= MONITOR_DEVICE_COUNT) return;

    monitor_size_accept(&devices[device].size, token, now_clock());

    struct poll_wake* const wake = device == MONITOR_DEVICE_USB ? &usb_wake : &card_wake;
    wake->is_woken = 1;
    if (wake->thread_id > 0) WakeupThread(wake->thread_id);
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

    monitor_start_ticks = now_ticks();
    usb_activity_ticks = monitor_start_ticks;

    if (!card_space_resolve()) printf("launcher_monitor: card free space is not available\n");

    if (!usb_space_install()) printf("launcher_monitor: USB free space is not available\n");

    bdm_RegisterCallback(usb_callback);

    const int isStarted = start_thread(rpc_thread, &card_server) && start_thread(rpc_thread, &usb_server) &&
                          start_thread(card_poll_thread_main, NULL) && start_thread(usb_poll_thread, NULL);
    if (!isStarted)
    {
        usb_space_uninstall();
        return MODULE_NO_RESIDENT_END;
    }

    printf("launcher_monitor: started\n");
    return MODULE_RESIDENT_END;
}
