#include "Core/SpscRing.h"
#include "Storage/BatchReader.h"
#include "Storage/Device.h"
#include "Storage/EntryKind.h"
#include "Storage/FileDate.h"
#include "Storage/MonitorTable.h"
#include "Storage/SizeWait.h"

extern "C"
{
#include "BatchPack.h"
#include "CardExports.h"
#include "DeviceState.h"
#include "UsbExports.h"
#include "UsbVolume.h"
}

#include <cstdio>
#include <cstring>
#include <string>

namespace
{
    int failures = 0;
    int checks = 0;

    void Check(const bool condition, const char* const text, const int line)
    {
        checks++;
        if (condition) return;

        failures++;
        std::printf("FAIL line %d: %s\n", line, text);
    }

#define CHECK(condition) Check((condition), #condition, __LINE__)

    void TestRing()
    {
        Core::SpscRing<u32, 4> ring;
        u32 value = 0;

        CHECK(ring.IsEmpty());
        CHECK(!ring.Pop(value));

        CHECK(ring.Push(1));
        CHECK(ring.Push(2));
        CHECK(ring.Push(3));
        CHECK(!ring.Push(4));

        CHECK(ring.Pop(value) && value == 1);
        CHECK(ring.Push(4));
        CHECK(ring.Pop(value) && value == 2);
        CHECK(ring.Pop(value) && value == 3);
        CHECK(ring.Pop(value) && value == 4);
        CHECK(ring.IsEmpty());

        for (u32 i = 0; i < 100; i++)
        {
            CHECK(ring.Push(i));
            CHECK(ring.Pop(value) && value == i);
        }
    }

    monitor_table CompleteTable(const u32 sequence)
    {
        monitor_table table = {};
        table.sequence_head = sequence;
        table.sequence_tail = sequence;
        table.slots[2].state = MONITOR_STATE_READY;
        return table;
    }

    void Store(volatile monitor_table& target, const monitor_table& value)
    {
        const u32* const from = reinterpret_cast<const u32*>(&value);
        volatile u32* const to = reinterpret_cast<volatile u32*>(&target);

        for (usize i = 0; i < sizeof(monitor_table) / sizeof(u32); i++) to[i] = from[i];
    }

    void TestTableRead()
    {
        volatile monitor_table source;
        Store(source, CompleteTable(7));
        monitor_table copy = {};

        CHECK(Storage::ReadTable(source, copy));
        CHECK(copy.sequence_head == 7 && copy.slots[2].state == MONITOR_STATE_READY);

        source.sequence_tail = 6;
        CHECK(!Storage::ReadTable(source, copy));

        Store(source, CompleteTable(8));
        u32 calls = 0;
        const auto tearOnce = [&calls](const volatile monitor_table& from, monitor_table& to)
        {
            Storage::CopyTableWords(from, to);
            if (calls++ == 0) const_cast<volatile monitor_table&>(from).sequence_tail = 9;
        };
        CHECK(!Storage::ReadTable(source, copy, tearOnce));
        CHECK(calls == Storage::TABLE_READ_ATTEMPTS);

        Store(source, CompleteTable(10));
        calls = 0;
        const auto changeOnce = [&calls](const volatile monitor_table& from, monitor_table& to)
        {
            Storage::CopyTableWords(from, to);
            if (calls++ > 0) return;

            volatile monitor_table& writable = const_cast<volatile monitor_table&>(from);
            writable.sequence_head = 11;
            writable.sequence_tail = 11;
        };
        CHECK(Storage::ReadTable(source, copy, changeOnce));
        CHECK(copy.sequence_head == 11 && copy.sequence_tail == 11);
        CHECK(calls == 2);
    }

    void TestStates()
    {
        CHECK(static_cast<u8>(Storage::DeviceState::ABSENT) == MONITOR_STATE_ABSENT);
        CHECK(static_cast<u8>(Storage::DeviceState::REMOVED) == MONITOR_STATE_REMOVED);
        CHECK(static_cast<u8>(Storage::DeviceState::COUNT) == MONITOR_STATE_COUNT);
        CHECK(Storage::IsReadable(Storage::DeviceState::READY));
        CHECK(Storage::IsReadable(Storage::DeviceState::SLOW));
        CHECK(!Storage::IsReadable(Storage::DeviceState::UNRESPONSIVE));
        CHECK(Storage::IsStartingUp(Storage::DeviceState::MOUNTING));
    }

    monitor_observation Observe(const uint8_t media, const uint32_t age)
    {
        monitor_observation observation;
        observation.media = media;
        observation.operation_age_ms = age;
        return observation;
    }

    void TestMachine()
    {
        monitor_machine machine;
        monitor_machine_init(&machine);
        CHECK(machine.state == MONITOR_STATE_ABSENT);

        CHECK(monitor_machine_begin_probe(&machine));
        CHECK(machine.state == MONITOR_STATE_PROBING);
        CHECK(!monitor_machine_begin_probe(&machine));

        monitor_observation observation = Observe(MONITOR_MEDIA_DETECTED, 0);
        CHECK(monitor_machine_observe(&machine, &observation));
        CHECK(machine.state == MONITOR_STATE_MOUNTING);
        CHECK(machine.generation == 0);

        observation = Observe(MONITOR_MEDIA_OPENABLE, 0);
        CHECK(monitor_machine_observe(&machine, &observation));
        CHECK(machine.state == MONITOR_STATE_READY);
        CHECK(machine.generation == 1);

        observation = Observe(MONITOR_MEDIA_OPENABLE, MONITOR_SLOW_MS);
        CHECK(monitor_machine_observe(&machine, &observation));
        CHECK(machine.state == MONITOR_STATE_SLOW);
        CHECK(machine.generation == 1);

        observation = Observe(MONITOR_MEDIA_OPENABLE, MONITOR_UNRESPONSIVE_MS);
        CHECK(monitor_machine_observe(&machine, &observation));
        CHECK(machine.state == MONITOR_STATE_UNRESPONSIVE);

        observation = Observe(MONITOR_MEDIA_OPENABLE, 0);
        CHECK(monitor_machine_observe(&machine, &observation));
        CHECK(machine.state == MONITOR_STATE_READY);
        CHECK(machine.generation == 1);

        observation = Observe(MONITOR_MEDIA_NONE, 0);
        CHECK(monitor_machine_observe(&machine, &observation));
        CHECK(machine.state == MONITOR_STATE_REMOVED);
        CHECK(machine.generation == 2);

        CHECK(monitor_machine_observe(&machine, &observation));
        CHECK(machine.state == MONITOR_STATE_ABSENT);
        CHECK(!monitor_machine_observe(&machine, &observation));
    }

    void TestMountLimit()
    {
        monitor_machine machine;
        monitor_machine_init(&machine);
        const monitor_observation detected = Observe(MONITOR_MEDIA_DETECTED, 0);

        for (u32 i = 0; i < MONITOR_MOUNT_ATTEMPT_LIMIT; i++)
        {
            (void)monitor_machine_observe(&machine, &detected);
            CHECK(machine.state == MONITOR_STATE_MOUNTING);
        }

        (void)monitor_machine_observe(&machine, &detected);
        CHECK(machine.state == MONITOR_STATE_ABSENT);
    }

    void TestBatch()
    {
        static monitor_batch batch;
        monitor_batch_begin(&batch, 5, 10);
        CHECK(batch.generation == 5 && batch.count == 0 && batch.next_cursor == 10);

        monitor_entry_fields fields = {};
        fields.name = "icon.sys";
        fields.size = 964;
        fields.year = 2026;
        fields.month = 12;
        fields.day = 12;
        fields.hour = 23;
        fields.minute = 41;
        CHECK(monitor_batch_add(&batch, &fields));

        fields.name = "BADATA-SYSTEM";
        fields.is_directory = 1;
        CHECK(monitor_batch_add(&batch, &fields));
        CHECK(batch.count == 2 && batch.next_cursor == 12);

        Storage::BatchReader reader(batch);
        Storage::BatchItem item;

        CHECK(reader.Next(item));
        CHECK(item.Name == "icon.sys" && item.Size == 964 && item.Year == 2026 && item.Month == 12 && item.Day == 12);
        CHECK(item.Hour == 23 && item.Minute == 41);
        CHECK(!item.IsDirectory);

        CHECK(reader.Next(item));
        CHECK(item.Name == "BADATA-SYSTEM" && item.IsDirectory);
        CHECK(!reader.Next(item));
    }

    void TestBatchFull()
    {
        static monitor_batch batch;
        monitor_batch_begin(&batch, 1, 0);

        const std::string name(200, 'n');
        monitor_entry_fields fields = {};
        fields.name = name.c_str();

        u32 added = 0;
        while (monitor_batch_add(&batch, &fields)) added++;

        const u32 used = batch.used_bytes;
        CHECK(added == MONITOR_BATCH_DATA_BYTES / monitor_entry_bytes(200));
        CHECK(!monitor_batch_add(&batch, &fields));
        CHECK(batch.used_bytes == used && batch.count == added);

        Storage::BatchReader reader(batch);
        Storage::BatchItem item;
        u32 read = 0;
        while (reader.Next(item))
        {
            CHECK(item.Name.size() == 200);
            read++;
        }

        CHECK(read == added);
    }

    void TestBatchDamaged()
    {
        static monitor_batch batch;
        monitor_batch_begin(&batch, 1, 0);

        monitor_entry_fields fields = {};
        fields.name = "abc";
        CHECK(monitor_batch_add(&batch, &fields));

        batch.count = 50;
        batch.used_bytes = 5;
        Storage::BatchReader shortBatch(batch);
        Storage::BatchItem item;
        CHECK(!shortBatch.Next(item));

        batch.used_bytes = 20;
        batch.data[9] = 255;
        Storage::BatchReader longName(batch);
        CHECK(!longName.Next(item));
    }

    void TestCardStatus()
    {
        CHECK(monitor_classify_card_status(0) == MONITOR_PROBE_PRESENT);
        CHECK(monitor_classify_card_status(-MONITOR_ERROR_NO_ENTRY) == MONITOR_PROBE_PRESENT);
        CHECK(monitor_classify_card_status(-MONITOR_ERROR_NO_DEVICE_ADDRESS) == MONITOR_PROBE_MISSING);
        CHECK(monitor_classify_card_status(-MONITOR_ERROR_NO_DEVICE) == MONITOR_PROBE_MISSING);
        CHECK(monitor_classify_card_status(-MONITOR_ERROR_NO_FORMAT) == MONITOR_PROBE_MISSING);
        CHECK(monitor_classify_card_status(-MONITOR_ERROR_NO_CARD) == MONITOR_PROBE_MISSING);

        // -24 is "no free handle". It says nothing about the card.
        CHECK(monitor_classify_card_status(-24) == MONITOR_PROBE_UNKNOWN);
        CHECK(monitor_classify_card_status(-5) == MONITOR_PROBE_UNKNOWN);
    }

    void TestFreeSize()
    {
        CHECK(monitor_free_kib(MONITOR_CARD_TYPE_PS2, 0) == 0);
        CHECK(monitor_free_kib(MONITOR_CARD_TYPE_PS2, 7000) == 7000);
        CHECK(monitor_free_kib(MONITOR_CARD_TYPE_PS2, -5) == MONITOR_FREE_UNKNOWN);
        CHECK(monitor_free_kib(1, 100) == MONITOR_FREE_UNKNOWN);
        CHECK(monitor_free_kib(0, 100) == MONITOR_FREE_UNKNOWN);
    }

    // The entries of `rom0:MCMAN` of one BIOS: a stub at ordinals 1 to 3 and real functions at 38 and 39.
    void FillMcmanTable(u32 (&table)[44])
    {
        for (u32 i = 0; i < 43; i++) table[i] = 0x1000 + i * 4;

        table[1] = table[2] = table[3] = 0xC4;
        table[41] = table[42] = 0xC4;
        table[MONITOR_MCMAN_ORDINAL_FREE_CLUSTERS] = 0x234;
        table[MONITOR_MCMAN_ORDINAL_CARD_TYPE] = 0x1FC;
        table[43] = 0;
    }

    void TestCardExports()
    {
        u32 table[44];
        u32 clusters = 0;
        u32 type = 0;

        FillMcmanTable(table);
        CHECK(monitor_check_card_exports(MONITOR_MCMAN_VERSION, table, &clusters, &type));
        CHECK(clusters == 0x234 && type == 0x1FC);

        clusters = type = 0;
        CHECK(!monitor_check_card_exports(0x203, table, &clusters, &type));
        CHECK(!monitor_check_card_exports(0x102, table, &clusters, &type));
        CHECK(!monitor_check_card_exports(0, table, &clusters, &type));
        CHECK(clusters == 0 && type == 0);

        FillMcmanTable(table);
        table[MONITOR_MCMAN_ORDINAL_FREE_CLUSTERS] = 0xC4;
        CHECK(!monitor_check_card_exports(MONITOR_MCMAN_VERSION, table, &clusters, &type));

        FillMcmanTable(table);
        table[MONITOR_MCMAN_ORDINAL_CARD_TYPE] = 0xC4;
        CHECK(!monitor_check_card_exports(MONITOR_MCMAN_VERSION, table, &clusters, &type));

        FillMcmanTable(table);
        table[MONITOR_MCMAN_ORDINAL_CARD_TYPE] = table[MONITOR_MCMAN_ORDINAL_FREE_CLUSTERS];
        CHECK(!monitor_check_card_exports(MONITOR_MCMAN_VERSION, table, &clusters, &type));

        FillMcmanTable(table);
        table[MONITOR_MCMAN_ORDINAL_FREE_CLUSTERS] = 0;
        CHECK(!monitor_check_card_exports(MONITOR_MCMAN_VERSION, table, &clusters, &type));

        // A table that ends at ordinal 38 has no function at ordinal 39.
        FillMcmanTable(table);
        table[MONITOR_MCMAN_ORDINAL_CARD_TYPE] = 0;
        CHECK(!monitor_check_card_exports(MONITOR_MCMAN_VERSION, table, &clusters, &type));

        FillMcmanTable(table);
        table[20] = 0;
        CHECK(!monitor_check_card_exports(MONITOR_MCMAN_VERSION, table, &clusters, &type));
    }

    void TestIomanExports()
    {
        u32 table[22] = {};
        table[MONITOR_IOMAN_ORDINAL_ADD_DRV] = 0x300;
        table[MONITOR_IOMAN_ORDINAL_DEL_DRV] = 0x340;

        CHECK(monitor_check_ioman_exports(0x101, table));
        CHECK(monitor_check_ioman_exports(0x102, table));
        CHECK(!monitor_check_ioman_exports(0x201, table));
        CHECK(!monitor_check_ioman_exports(0, table));

        table[MONITOR_IOMAN_ORDINAL_ADD_DRV] = 0;
        CHECK(!monitor_check_ioman_exports(0x101, table));

        table[MONITOR_IOMAN_ORDINAL_ADD_DRV] = 0x300;
        table[MONITOR_IOMAN_ORDINAL_DEL_DRV] = 0;
        CHECK(!monitor_check_ioman_exports(0x101, table));

        table[MONITOR_IOMAN_ORDINAL_DEL_DRV] = 0x300;
        CHECK(!monitor_check_ioman_exports(0x101, table));
    }

    void TestReadForRequest()
    {
        CHECK(monitor_may_read_for_request(MONITOR_STATE_READY, 0));
        CHECK(!monitor_may_read_for_request(MONITOR_STATE_READY, 1));
        CHECK(!monitor_may_read_for_request(MONITOR_STATE_SLOW, 0));
        CHECK(!monitor_may_read_for_request(MONITOR_STATE_REMOVED, 0));
    }

    struct Volume
    {
        u8 Boot[MONITOR_SECTOR_BYTES] = {};
        u8 Info[MONITOR_SECTOR_BYTES] = {};
    };

    void Store(u8* const bytes, const u32 value, const u32 count)
    {
        for (u32 i = 0; i < count; i++) bytes[i] = static_cast<u8>(value >> (8 * i));
    }

    // A FAT32 volume of 1000000 clusters with 32 KiB each.
    Volume Fat32Volume(const u32 freeClusters)
    {
        Volume volume;
        Store(volume.Boot + 11, 512, 2);
        volume.Boot[13] = 64;
        Store(volume.Boot + 14, 32, 2);
        volume.Boot[16] = 2;
        Store(volume.Boot + 32, 32 + 2 * 7813 + 64 * 1000000, 4);
        Store(volume.Boot + 36, 7813, 4);
        Store(volume.Boot + 48, 1, 2);
        Store(volume.Boot + 510, 0xAA55, 2);

        Store(volume.Info, 0x41615252, 4);
        Store(volume.Info + 484, 0x61417272, 4);
        Store(volume.Info + 488, freeClusters, 4);
        Store(volume.Info + 508, 0xAA550000, 4);
        return volume;
    }

    bool IsQuick(const Volume& volume)
    {
        return monitor_is_free_space_quick(volume.Boot, volume.Info) != 0;
    }

    void TestFat32FreeCount()
    {
        CHECK(IsQuick(Fat32Volume(0)));
        CHECK(IsQuick(Fat32Volume(1000000)));
        CHECK(!IsQuick(Fat32Volume(1000001)));
        CHECK(!IsQuick(Fat32Volume(0xFFFFFFFF)));

        for (const u32 offset : {0u, 484u, 508u})
        {
            Volume volume = Fat32Volume(500);
            volume.Info[offset + 3] ^= 0xFF;
            CHECK(!IsQuick(volume));
        }

        Volume moved = Fat32Volume(500);
        Store(moved.Boot + 48, 2, 2);
        CHECK(!IsQuick(moved));
    }

    void TestOtherVolumes()
    {
        Volume fat16;
        Store(fat16.Boot + 11, 512, 2);
        fat16.Boot[13] = 4;
        Store(fat16.Boot + 14, 1, 2);
        fat16.Boot[16] = 2;
        Store(fat16.Boot + 17, 512, 2);
        Store(fat16.Boot + 22, 200, 2);
        Store(fat16.Boot + 32, 1 + 32 + 400 + 4 * 50000, 4);
        Store(fat16.Boot + 510, 0xAA55, 2);
        CHECK(IsQuick(fat16));

        Volume exfat;
        std::memcpy(exfat.Boot + 3, "EXFAT   ", 8);
        Store(exfat.Boot + 92, MONITOR_EXFAT_CLUSTER_LIMIT, 4);
        Store(exfat.Boot + 510, 0xAA55, 2);
        CHECK(IsQuick(exfat));
        Store(exfat.Boot + 92, MONITOR_EXFAT_CLUSTER_LIMIT + 1, 4);
        CHECK(!IsQuick(exfat));

        CHECK(!IsQuick(Volume{}));

        Volume noClusterSize = Fat32Volume(500);
        noClusterSize.Boot[13] = 0;
        CHECK(!IsQuick(noClusterSize));

        Volume largeFat = Fat32Volume(500);
        Store(largeFat.Boot + 36, 0xFFFFFFFF, 4);
        CHECK(!IsQuick(largeFat));

        Volume unsignedBoot = Fat32Volume(500);
        unsignedBoot.Boot[510] = 0;
        CHECK(!IsQuick(unsignedBoot));
    }

    void TestProbeUsb()
    {
        CHECK(monitor_may_probe_usb(1, 0));
        CHECK(!monitor_may_probe_usb(0, 0));
        CHECK(!monitor_may_probe_usb(0, MONITOR_USB_REGISTER_WAIT_MS - 1));
        CHECK(monitor_may_probe_usb(0, MONITOR_USB_REGISTER_WAIT_MS));
    }

    void TestKibOfBytes()
    {
        CHECK(monitor_kib_of_bytes(0, 0) == 0);
        CHECK(monitor_kib_of_bytes(0, 1023) == 0);
        CHECK(monitor_kib_of_bytes(0, 1024) == 1);
        CHECK(monitor_kib_of_bytes(0, 30ull * 1024 * 1024 * 1024) == 30u * 1024 * 1024);
        CHECK(monitor_kib_of_bytes(-6, 4096) == MONITOR_FREE_UNKNOWN);
        CHECK(monitor_kib_of_bytes(-1, 0) == MONITOR_FREE_UNKNOWN);

        const u64 limit = static_cast<u64>(MONITOR_FREE_UNKNOWN) * 1024;
        CHECK(monitor_kib_of_bytes(0, limit - 1024) == MONITOR_FREE_UNKNOWN - 1);
        CHECK(monitor_kib_of_bytes(0, limit) == MONITOR_FREE_UNKNOWN - 1);
        CHECK(monitor_kib_of_bytes(0, ~0ull) == MONITOR_FREE_UNKNOWN - 1);
    }

    int typeCalls = 0;
    int freeCalls = 0;
    int cardType = 0;
    int clusterCount = 0;

    int FakeType(int, int)
    {
        typeCalls++;
        return cardType;
    }

    int FakeFree(int, int)
    {
        freeCalls++;
        return clusterCount;
    }

    void TestQueryOrder()
    {
        typeCalls = freeCalls = 0;
        cardType = MONITOR_CARD_TYPE_PS2;
        clusterCount = 5000;
        CHECK(monitor_query_free_kib(FakeType, FakeFree, 0) == 5000);
        CHECK(typeCalls == 1 && freeCalls == 1);

        typeCalls = freeCalls = 0;
        cardType = 1;
        CHECK(monitor_query_free_kib(FakeType, FakeFree, 1) == MONITOR_FREE_UNKNOWN);
        CHECK(typeCalls == 1 && freeCalls == 0);

        typeCalls = freeCalls = 0;
        cardType = 0;
        CHECK(monitor_query_free_kib(FakeType, FakeFree, 1) == MONITOR_FREE_UNKNOWN);
        CHECK(typeCalls == 1 && freeCalls == 0);

        typeCalls = freeCalls = 0;
        cardType = MONITOR_CARD_TYPE_PS2;
        clusterCount = -3;
        CHECK(monitor_query_free_kib(FakeType, FakeFree, 0) == MONITOR_FREE_UNKNOWN);
        CHECK(typeCalls == 1 && freeCalls == 1);
    }

    void TestFreeAfterMedia()
    {
        CHECK(monitor_free_after_media(MONITOR_MEDIA_OPENABLE, 700) == 700);
        CHECK(monitor_free_after_media(MONITOR_MEDIA_NONE, 700) == MONITOR_FREE_UNKNOWN);
        CHECK(monitor_free_after_media(MONITOR_MEDIA_DETECTED, 700) == MONITOR_FREE_UNKNOWN);
        CHECK(monitor_free_after_media(MONITOR_MEDIA_NONE, MONITOR_FREE_UNKNOWN) == MONITOR_FREE_UNKNOWN);
    }

    monitor_slot SlotOf(const monitor_size& size)
    {
        monitor_slot slot = {};
        slot.size_token = size.token;
        slot.size_phase = size.phase;
        return slot;
    }

    u64 Ms(const u64 milliseconds)
    {
        return milliseconds * MONITOR_TICKS_PER_MS;
    }

    u64 Clock(const u32 high, const u32 low)
    {
        return (static_cast<u64>(high) << 32) | low;
    }

    void TestSizeWindow()
    {
        monitor_size size = {};

        CHECK(!monitor_size_take(&size, Ms(0)));

        monitor_size_accept(&size, 5, Ms(1000));
        CHECK(monitor_size_take(&size, Ms(1000 + MONITOR_REFRESH_WINDOW_MS - 1)));
        CHECK(size.token == 5 && size.phase == MONITOR_SIZE_IDLE);
        CHECK(!monitor_size_take(&size, Ms(1000)));

        monitor_size_start(&size);
        CHECK(size.phase == MONITOR_SIZE_STARTED);
        monitor_size_finish(&size);
        CHECK(size.phase == MONITOR_SIZE_DONE && size.token == 5);

        // A request that is not open is dropped. The slot keeps the answer to the earlier request.
        monitor_size_accept(&size, 6, Ms(5000));
        CHECK(!monitor_size_take(&size, Ms(5000 + MONITOR_REFRESH_WINDOW_MS)));
        CHECK(size.token == 5 && size.phase == MONITOR_SIZE_DONE);
        CHECK(!monitor_size_take(&size, Ms(5000)));

        // The low word of the clock wraps after 116.5 s. The age stays right over the wrap.
        monitor_size_accept(&size, 7, Clock(0, 0xFFFFFFFFu - Ms(100) + 1));
        CHECK(monitor_size_take(&size, Clock(1, static_cast<u32>(Ms(200)) - 0)));
        CHECK(size.token == 7);

        monitor_size_accept(&size, 8, Clock(0, 0xFFFFFFFFu - Ms(100) + 1));
        CHECK(!monitor_size_take(&size, Clock(1, static_cast<u32>(Ms(MONITOR_REFRESH_WINDOW_MS - 100)))));
        CHECK(size.token == 7);

        monitor_size_accept(&size, 9, Clock(0, 0xFFFFFFFFu - Ms(100) + 1));
        CHECK(monitor_size_take(&size, Clock(1, static_cast<u32>(Ms(MONITOR_REFRESH_WINDOW_MS - 101)))));

        // A request that is older than the wrap time of the low word is not open.
        monitor_size_accept(&size, 10, Clock(0, 5000));
        CHECK(!monitor_size_take(&size, Clock(1, 5000)));

        monitor_size_accept(&size, 11, Clock(0, 5000));
        CHECK(!monitor_size_take(&size, Clock(2, 5000 + static_cast<u32>(Ms(10)))));
    }

    void TestSizeWait()
    {
        Storage::SizeWait wait;
        wait.Token = 6;

        monitor_slot slot = {};
        slot.size_token = 5;
        slot.size_phase = MONITOR_SIZE_DONE;

        // The answer to an earlier request does not end this wait, and a stale start does not start it.
        CHECK(Storage::StepSizeWait(wait, slot, 0) == Storage::SizeWaitResult::WAITING);
        slot.size_phase = MONITOR_SIZE_STARTED;
        CHECK(Storage::StepSizeWait(wait, slot, 100) == Storage::SizeWaitResult::WAITING);
        CHECK(!wait.IsStarted);
        CHECK(Storage::StepSizeWait(wait, slot, Storage::SIZE_START_LIMIT_MS - 1) == Storage::SizeWaitResult::WAITING);
        CHECK(Storage::StepSizeWait(wait, slot, Storage::SIZE_START_LIMIT_MS) == Storage::SizeWaitResult::NOT_STARTED);

        wait = {};
        wait.Token = 6;
        slot.size_token = 6;
        slot.size_phase = MONITOR_SIZE_IDLE;
        CHECK(Storage::StepSizeWait(wait, slot, 0) == Storage::SizeWaitResult::WAITING);
        CHECK(!wait.IsStarted);

        slot.size_phase = MONITOR_SIZE_STARTED;
        CHECK(Storage::StepSizeWait(wait, slot, 40) == Storage::SizeWaitResult::WAITING);
        CHECK(wait.IsStarted && wait.StartedAtMs == 40);

        // After the start the start limit does not apply, the long limit does.
        CHECK(Storage::StepSizeWait(wait, slot, Storage::SIZE_START_LIMIT_MS + 5000) == Storage::SizeWaitResult::WAITING);
        CHECK(Storage::StepSizeWait(wait, slot, 40 + Storage::SIZE_DONE_LIMIT_MS - 1) == Storage::SizeWaitResult::WAITING);
        CHECK(Storage::StepSizeWait(wait, slot, 40 + Storage::SIZE_DONE_LIMIT_MS) == Storage::SizeWaitResult::TOO_LONG);

        slot.size_phase = MONITOR_SIZE_DONE;
        CHECK(Storage::StepSizeWait(wait, slot, 3000) == Storage::SizeWaitResult::DONE);

        // An answer without a seen start ends the wait.
        wait = {};
        wait.Token = 9;
        slot.size_token = 9;
        CHECK(Storage::StepSizeWait(wait, slot, 20) == Storage::SizeWaitResult::DONE);

        CHECK(Storage::NextSizeToken(0) == 1);
        CHECK(Storage::NextSizeToken(41) == 42);
        CHECK(Storage::NextSizeToken(0xFFFFFFFFu) == 1);
    }

    // The EE sends a request, gives up, and sends the next one. The late answer to the first request must not end the
    // wait for the second request.
    void TestLateAnswer()
    {
        monitor_size size = {};
        monitor_size_accept(&size, 1, Ms(0));
        CHECK(monitor_size_take(&size, Ms(10)));
        monitor_size_start(&size);

        Storage::SizeWait first;
        first.Token = 1;
        CHECK(Storage::StepSizeWait(first, SlotOf(size), 20) == Storage::SizeWaitResult::WAITING);
        CHECK(first.IsStarted);

        // The query of request 1 is still active. The EE sends request 2 after its limit.
        Storage::SizeWait second;
        second.Token = 2;
        monitor_size_accept(&size, 2, Ms(20000));
        CHECK(Storage::StepSizeWait(second, SlotOf(size), 0) == Storage::SizeWaitResult::WAITING);

        monitor_size_finish(&size);
        CHECK(Storage::StepSizeWait(first, SlotOf(size), 30) == Storage::SizeWaitResult::DONE);
        CHECK(Storage::StepSizeWait(second, SlotOf(size), 40) == Storage::SizeWaitResult::WAITING);
        CHECK(!second.IsStarted);

        CHECK(monitor_size_take(&size, Ms(20100)));
        CHECK(Storage::StepSizeWait(second, SlotOf(size), 50) == Storage::SizeWaitResult::WAITING);
        monitor_size_start(&size);
        CHECK(Storage::StepSizeWait(second, SlotOf(size), 60) == Storage::SizeWaitResult::WAITING);
        CHECK(second.IsStarted);
        monitor_size_finish(&size);
        CHECK(Storage::StepSizeWait(second, SlotOf(size), 70) == Storage::SizeWaitResult::DONE);
    }

    void TestRefreshWindow()
    {
        CHECK(monitor_is_refresh_open(0));
        CHECK(monitor_is_refresh_open(Ms(MONITOR_REFRESH_WINDOW_MS) - 1));
        CHECK(!monitor_is_refresh_open(Ms(MONITOR_REFRESH_WINDOW_MS)));
        CHECK(!monitor_is_refresh_open(0xFFFFFFFFFFFFFFFFull));
    }

    Storage::Stamp StampOf(const u16 year, const u8 month, const u8 day, const u8 hour, const u8 minute)
    {
        Storage::Stamp stamp;
        stamp.Year = year;
        stamp.Month = month;
        stamp.Day = day;
        stamp.Hour = hour;
        stamp.Minute = minute;
        return stamp;
    }

    bool IsStamp(const Storage::Stamp& stamp, const u16 year, const u8 month, const u8 day, const u8 hour, const u8 minute)
    {
        return stamp.Year == year && stamp.Month == month && stamp.Day == day && stamp.Hour == hour &&
               stamp.Minute == minute;
    }

    void TestReadStamp()
    {
        // The PCSX2 host device gives the years after 1900. A time from 04:00:27 on 13 December 2026.
        const u8 host[8] = {0, 27, 0, 4, 13, 12, 126, 0};
        CHECK(IsStamp(Storage::ReadStamp(host), 2026, 12, 13, 4, 0));

        const u8 absolute[8] = {0, 27, 30, 4, 13, 12, 0xEA, 0x07};
        CHECK(IsStamp(Storage::ReadStamp(absolute), 2026, 12, 13, 4, 30));

        const u8 empty[8] = {};
        CHECK(Storage::ReadStamp(empty).Year == 0);

        const u8 badMonth[8] = {0, 0, 0, 0, 13, 13, 126, 0};
        CHECK(Storage::ReadStamp(badMonth).Year == 0);

        const u8 badHour[8] = {0, 0, 0, 24, 13, 12, 126, 0};
        CHECK(Storage::ReadStamp(badHour).Year == 0);
    }

    void TestAddMinutes()
    {
        const i32 JST_TO_CST = -15 * 60;

        // The card shows a folder of the evening in the United States as the next day in Japan.
        CHECK(IsStamp(Storage::AddMinutes(StampOf(2026, 12, 14, 12, 0), JST_TO_CST), 2026, 12, 13, 21, 0));
        CHECK(IsStamp(Storage::AddMinutes(StampOf(2026, 12, 14, 0, 0), JST_TO_CST), 2026, 12, 13, 9, 0));
        CHECK(IsStamp(Storage::AddMinutes(StampOf(2026, 12, 14, 14, 59), JST_TO_CST), 2026, 12, 13, 23, 59));
        CHECK(IsStamp(Storage::AddMinutes(StampOf(2026, 12, 14, 15, 0), JST_TO_CST), 2026, 12, 14, 0, 0));

        CHECK(IsStamp(Storage::AddMinutes(StampOf(2026, 12, 13, 14, 19), 0), 2026, 12, 13, 14, 19));
        CHECK(IsStamp(Storage::AddMinutes(StampOf(2026, 12, 13, 14, 19), -9 * 60), 2026, 12, 13, 5, 19));

        // Month, year and leap day borders.
        CHECK(IsStamp(Storage::AddMinutes(StampOf(2027, 1, 1, 3, 0), -9 * 60), 2026, 12, 31, 18, 0));
        CHECK(IsStamp(Storage::AddMinutes(StampOf(2024, 3, 1, 5, 0), -9 * 60), 2024, 2, 29, 20, 0));
        CHECK(IsStamp(Storage::AddMinutes(StampOf(2026, 3, 1, 5, 0), -9 * 60), 2026, 2, 28, 20, 0));
        CHECK(IsStamp(Storage::AddMinutes(StampOf(2026, 12, 31, 23, 0), 9 * 60), 2027, 1, 1, 8, 0));
        CHECK(IsStamp(Storage::AddMinutes(StampOf(2100, 2, 28, 23, 0), 60), 2100, 3, 1, 0, 0));

        // The daylight saving hour and a zone that is not a whole number of hours (UTC+5:30).
        CHECK(IsStamp(Storage::AddMinutes(StampOf(2026, 7, 1, 0, 30), -9 * 60 + 330 + 60), 2026, 6, 30, 22, 0));

        const Storage::Stamp none;
        CHECK(Storage::AddMinutes(none, 600).Year == 0);
    }

    void TestStampLimits()
    {
        CHECK(Storage::IsValidStamp(StampOf(2024, 2, 29, 0, 0)));
        CHECK(!Storage::IsValidStamp(StampOf(2026, 2, 29, 0, 0)));
        CHECK(!Storage::IsValidStamp(StampOf(2100, 2, 29, 0, 0)));
        CHECK(Storage::IsValidStamp(StampOf(2000, 2, 29, 0, 0)));
        CHECK(Storage::IsValidStamp(StampOf(2026, 4, 30, 0, 0)));
        CHECK(!Storage::IsValidStamp(StampOf(2026, 4, 31, 0, 0)));
        CHECK(!Storage::IsValidStamp(StampOf(2026, 11, 31, 0, 0)));
        CHECK(Storage::IsValidStamp(StampOf(2026, 12, 31, 23, 59)));

        CHECK(Storage::IsValidStamp(StampOf(1900, 1, 1, 0, 0)));
        CHECK(!Storage::IsValidStamp(StampOf(1899, 12, 31, 0, 0)));
        CHECK(Storage::IsValidStamp(StampOf(2999, 12, 31, 0, 0)));
        CHECK(!Storage::IsValidStamp(StampOf(3000, 1, 1, 0, 0)));
        CHECK(!Storage::IsValidStamp(StampOf(65000, 1, 1, 0, 0)));

        const u8 hugeYear[8] = {0, 0, 0, 0, 1, 1, 0xFF, 0xFD};
        CHECK(Storage::ReadStamp(hugeYear).Year == 0);

        const u8 badDay[8] = {0, 0, 0, 0, 31, 4, 126, 0};
        CHECK(Storage::ReadStamp(badDay).Year == 0);

        const Storage::Stamp edge = StampOf(2999, 12, 31, 23, 59);
        CHECK(IsStamp(Storage::AddMinutes(edge, -15 * 60), 2999, 12, 31, 8, 59));
        CHECK(IsStamp(Storage::AddMinutes(StampOf(1900, 1, 1, 12, 0), 0), 1900, 1, 1, 12, 0));
    }

    void TestEntryKind()
    {
        using Storage::DriverStyle;
        using Storage::EntryKind;

        // The modes below are the raw modes that the emulator gave for each device.
        CHECK(Storage::KindOfMode(DriverStyle::EXTENDED, 0x2007) == EntryKind::FILE);
        CHECK(Storage::KindOfMode(DriverStyle::EXTENDED, 0x1007) == EntryKind::FOLDER);
        CHECK(Storage::KindOfMode(DriverStyle::BASIC, 0x0016) == EntryKind::FILE);
        CHECK(Storage::KindOfMode(DriverStyle::BASIC, 0x0027) == EntryKind::FOLDER);
        CHECK(Storage::KindOfMode(DriverStyle::BASIC, 0x0026) == EntryKind::FOLDER);
        CHECK(Storage::KindOfMode(DriverStyle::BASIC, 0x001F) == EntryKind::FILE);
        CHECK(Storage::KindOfMode(DriverStyle::BASIC, 0x002F) == EntryKind::FOLDER);

        // The bits of the other style do not give a type.
        CHECK(Storage::KindOfMode(DriverStyle::BASIC, 0x2007) == EntryKind::OTHER);
        CHECK(Storage::KindOfMode(DriverStyle::BASIC, 0x1007) == EntryKind::OTHER);
        CHECK(Storage::KindOfMode(DriverStyle::EXTENDED, 0x0016) == EntryKind::OTHER);
        CHECK(Storage::KindOfMode(DriverStyle::EXTENDED, 0x01B6 | 0x0020) == EntryKind::OTHER);

        // The PS1 flag of a memory card entry is not a folder.
        CHECK(Storage::KindOfMode(DriverStyle::BASIC, 0x1000 | 0x0017) == EntryKind::FILE);

        CHECK(Storage::KindOfMode(DriverStyle::EXTENDED, 0x4000 | 0x01FF) == EntryKind::OTHER);
        CHECK(Storage::KindOfMode(DriverStyle::BASIC, 0x0008 | 0x0007) == EntryKind::OTHER);
        CHECK(Storage::KindOfMode(DriverStyle::BASIC, 0) == EntryKind::OTHER);

        CHECK(Storage::StyleOf(Storage::DeviceId::USB) == DriverStyle::EXTENDED);
        CHECK(Storage::StyleOf(Storage::DeviceId::HOST) == DriverStyle::BASIC);
        CHECK(Storage::StyleOf(Storage::DeviceId::MEMORY_CARD_1) == DriverStyle::BASIC);
        CHECK(Storage::StyleOf(Storage::DeviceId::MEMORY_CARD_2) == DriverStyle::BASIC);

        Platform::IopStat stat;
        stat.Mode = 0x2007;
        stat.Size = (5ull << 32) | 16;
        const u8 modified[8] = {0, 0, 30, 4, 13, 12, 0xEA, 0x07};
        for (usize i = 0; i < 8; i++) stat.Modified[i] = modified[i];

        const Storage::EntryInfo info = Storage::InfoOf(DriverStyle::EXTENDED, stat);
        CHECK(info.Kind == EntryKind::FILE);
        CHECK(info.Size == ((5ull << 32) | 16));
        CHECK(IsStamp(info.Modified, 2026, 12, 13, 4, 30));

        stat.Modified[5] = 13;
        CHECK(Storage::InfoOf(DriverStyle::EXTENDED, stat).Modified.Year == 0);
    }

    void TestDirectoryMode()
    {
        CHECK(monitor_is_directory_mode(1, 0x1000));
        CHECK(monitor_is_directory_mode(1, 0x1000 | 0x01FF));
        CHECK(!monitor_is_directory_mode(1, 0x2000 | 0x01FF));
        CHECK(!monitor_is_directory_mode(1, 0x0020));

        CHECK(monitor_is_directory_mode(0, 0x0020 | 0x0007));
        CHECK(monitor_is_directory_mode(0, 0x0020 | 0x000F));
        CHECK(!monitor_is_directory_mode(0, 0x0010 | 0x000F));
        CHECK(!monitor_is_directory_mode(0, 0x0010 | 0x0007));

        // The attribute 0x1000 of a card entry is the PS1 flag, not a folder.
        CHECK(!monitor_is_directory_mode(0, 0x1000 | 0x0010));
    }
}

int main()
{
    TestRing();
    TestTableRead();
    TestStates();
    TestMachine();
    TestMountLimit();
    TestBatch();
    TestBatchFull();
    TestBatchDamaged();
    TestCardStatus();
    TestDirectoryMode();
    TestReadStamp();
    TestAddMinutes();
    TestStampLimits();
    TestEntryKind();
    TestFreeSize();
    TestRefreshWindow();
    TestCardExports();
    TestIomanExports();
    TestKibOfBytes();
    TestFat32FreeCount();
    TestOtherVolumes();
    TestReadForRequest();
    TestProbeUsb();
    TestQueryOrder();
    TestFreeAfterMedia();
    TestSizeWindow();
    TestSizeWait();
    TestLateAnswer();

    std::printf("%d checks, %d failures\n", checks, failures);
    return failures == 0 ? 0 : 1;
}
