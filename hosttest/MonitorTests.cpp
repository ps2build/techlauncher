#include "Core/SpscRing.h"
#include "Storage/BatchReader.h"
#include "Storage/Device.h"
#include "Storage/MonitorTable.h"

extern "C"
{
#include "BatchPack.h"
#include "CardExports.h"
#include "DeviceState.h"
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
        CHECK(monitor_batch_add(&batch, &fields));

        fields.name = "BADATA-SYSTEM";
        fields.is_directory = 1;
        CHECK(monitor_batch_add(&batch, &fields));
        CHECK(batch.count == 2 && batch.next_cursor == 12);

        Storage::BatchReader reader(batch);
        Storage::BatchItem item;

        CHECK(reader.Next(item));
        CHECK(item.Name == "icon.sys" && item.Size == 964 && item.Year == 2026 && item.Month == 12 && item.Day == 12);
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

    void TestRefreshWindow()
    {
        CHECK(monitor_is_refresh_open(0));
        CHECK(monitor_is_refresh_open(MONITOR_REFRESH_WINDOW_MS - 1));
        CHECK(!monitor_is_refresh_open(MONITOR_REFRESH_WINDOW_MS));
        CHECK(!monitor_is_refresh_open(0xFFFFFFFFu));
    }

    void TestDirectoryMode()
    {
        CHECK(monitor_is_directory_mode(1, 0x1000));
        CHECK(monitor_is_directory_mode(1, 0x1000 | 0x01FF));
        CHECK(!monitor_is_directory_mode(1, 0x2000 | 0x01FF));
        CHECK(!monitor_is_directory_mode(1, 0x0020));

        CHECK(monitor_is_directory_mode(0, 0x0020 | 0x0007));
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
    TestFreeSize();
    TestRefreshWindow();
    TestCardExports();
    TestQueryOrder();
    TestFreeAfterMedia();

    std::printf("%d checks, %d failures\n", checks, failures);
    return failures == 0 ? 0 : 1;
}
