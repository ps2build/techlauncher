#include "Storage/Monitor.h"



#include "Core/Log.h"

#include "Platform/Broker.h"

#include "Platform/Iop.h"

#include "Storage/MemoryCard.h"

#include "Storage/MonitorTable.h"

#include "Storage/Path.h"



#include <cstring>



#include <sifcmd.h>



namespace Storage

{

    namespace

    {

        // The worker calls `ServiceMonitor` once each second.

        constexpr u32 SIZE_REFRESH_CALLS = 10;

        constexpr u32 SIZE_UNKNOWN = 0xFFFFFFFF;


        // The time is longer than the UNRESPONSIVE limit of the monitor, thus a device that is only slow stays usable.
        constexpr u32 CALL_TIMEOUT_MILLISECONDS = 12000;



        // The uncached mirror of a cached address has this bit set. The IOP writes the table by DMA, thus the table

        // is never read through the cache.

        constexpr u32 UNCACHED_BIT = 0x20000000;

        constexpr u32 PHYSICAL_MASK = 0x1FFFFFFF;



        constexpr usize BROKER_STACK_BYTES = 16 * 1024;



        alignas(64) monitor_table table;



        alignas(16) u8 cardStack[BROKER_STACK_BYTES];

        alignas(16) u8 usbStack[BROKER_STACK_BYTES];

        Platform::Broker cardBroker;

        Platform::Broker usbBroker;



        volatile bool isRunning = false;

        volatile bool isHostRegistered = false;
        volatile bool isHostUnavailable = false;



        // Only the worker writes these tables. A value is one word, thus a read is always complete.

        volatile u32 freeBytes[DEVICE_COUNT] = {SIZE_UNKNOWN, SIZE_UNKNOWN, SIZE_UNKNOWN, SIZE_UNKNOWN};

        DeviceState logged[DEVICE_COUNT] = {};

        u32 callsSinceSize[DEVICE_COUNT] = {};



        const char* NameOf(const DeviceState state)

        {

            constexpr const char* NAMES[static_cast<usize>(DeviceState::COUNT)] = {

                "absent", "probing", "mounting", "ready", "slow", "unresponsive", "removed",

            };



            return NAMES[static_cast<usize>(state)];

        }



        const volatile monitor_table& UncachedTable()

        {

            const u32 address = reinterpret_cast<u32>(&table) | UNCACHED_BIT;

            return *reinterpret_cast<const volatile monitor_table*>(address);

        }



        Platform::Broker& BrokerOf(const DeviceId id)

        {

            return id == DeviceId::USB ? usbBroker : cardBroker;

        }



        DeviceState ReadState(const DeviceId id)

        {

            if (!IsMonitored(id)) return isHostRegistered && !isHostUnavailable ? DeviceState::READY : DeviceState::ABSENT;



            static monitor_table snapshot;



            // A table that is not complete leaves the last complete table in the snapshot.

            monitor_table fresh;

            if (ReadTable(UncachedTable(), fresh)) snapshot = fresh;



            const u8 state = snapshot.slots[static_cast<usize>(id)].state;

            return state < static_cast<u8>(DeviceState::COUNT) ? static_cast<DeviceState>(state) : DeviceState::ABSENT;

        }



        bool CallMonitor(Platform::Broker& broker, const monitor_request& request, monitor_batch& reply)

        {

            Platform::BrokerCall call;

            call.Command = request.command;

            call.Request = &request;

            call.RequestSize = sizeof(request);

            call.Reply = &reply;

            call.ReplySize = sizeof(reply);

            call.TimeoutMilliseconds = CALL_TIMEOUT_MILLISECONDS;



            return broker.Call(call) == Platform::CallResult::OK;

        }



        bool BindTable()

        {

            SifWriteBackDCache(&table, sizeof(table));



            monitor_request request = {};

            request.command = MONITOR_COMMAND_BIND_TABLE;

            request.table_address = reinterpret_cast<u32>(&table) & PHYSICAL_MASK;



            static monitor_batch reply;

            return CallMonitor(cardBroker, request, reply);

        }



        void LogChange(const DeviceId id, const DeviceState state)

        {

            const usize index = static_cast<usize>(id);

            if (state == logged[index]) return;



            logged[index] = state;

            Core::Log("Storage: %s is %s", Describe(id).Label, NameOf(state));

            if (!IsReadable(state)) freeBytes[index] = SIZE_UNKNOWN;

            callsSinceSize[index] = SIZE_REFRESH_CALLS;

        }



        void RefreshSize(const DeviceId id)

        {

            const DeviceInfo& device = Describe(id);

            const usize index = static_cast<usize>(id);

            if (device.CardPort < 0 || !IsReadable(logged[index])) return;



            callsSinceSize[index]++;

            if (callsSinceSize[index] < SIZE_REFRESH_CALLS) return;



            callsSinceSize[index] = 0;



            CardInfo info;

            freeBytes[index] = ReadCardInfo(device.CardPort, info) && info.IsFormatted ? info.FreeBytes : SIZE_UNKNOWN;

        }



        BatchResult ResultOf(const bool isCalled, const monitor_batch& reply, const u32 generation)

        {

            if (!isCalled) return BatchResult::UNAVAILABLE;



            return reply.generation == generation && reply.status == MONITOR_STATUS_OK ? BatchResult::OK

                                                                                       : BatchResult::FAILED;

        }



        void CopyFolder(monitor_request& request, const std::string_view folder)

        {

            const usize length = folder.size() < MONITOR_PATH_BYTES - 1 ? folder.size() : MONITOR_PATH_BYTES - 1;



            std::memcpy(request.path, folder.data(), length);

            request.path[length] = 0;

        }

    }



    bool StartMonitor()

    {

        if (!Platform::LoadMonitorModule()) return false;



        const bool isStarted = cardBroker.Start(MONITOR_SERVER_CARDS, cardStack) && usbBroker.Start(MONITOR_SERVER_USB, usbStack);

        if (!isStarted || !BindTable())

        {

            Core::Log("Storage: The monitor did not start");

            return false;

        }



        isRunning = true;

        Core::Log("Storage: The monitor runs");

        return true;

    }



    bool IsMonitorRunning()

    {

        return isRunning;

    }



    bool IsServedByMonitor(const DeviceId id)

    {

        return isRunning && IsMonitored(id);

    }



    void ServiceMonitor()

    {

        for (usize i = 0; i < DEVICE_COUNT; i++)

        {

            const DeviceId id = static_cast<DeviceId>(i);



            LogChange(id, StateOf(id));

            RefreshSize(id);

        }

    }



    void NoteBootProgram(const char* const program)

    {

        isHostRegistered = program != nullptr && IsHostProgram(program);

    }



    void NoteHostUnavailable()
    {
        if (!isHostRegistered || isHostUnavailable) return;

        isHostUnavailable = true;
        Core::Log("Storage: The device host: is not on the IOP");
    }

    bool IsListed(const DeviceId id)

    {

        return !Describe(id).IsOptional || IsReadable(StateOf(id));

    }



    DeviceState StateOf(const DeviceId id)

    {

        return ReadState(id);

    }



    bool FreeBytesOf(const DeviceId id, u32& bytes)

    {

        const u32 value = freeBytes[static_cast<usize>(id)];

        if (value == SIZE_UNKNOWN) return false;



        bytes = value;

        return true;

    }



    BatchResult ReadBatch(const DeviceId id, const std::string_view folder, const u32 generation, const u32 cursor,

                          monitor_batch& batch)

    {

        if (!IsServedByMonitor(id)) return BatchResult::UNAVAILABLE;



        monitor_request request = {};

        request.command = MONITOR_COMMAND_LIST;

        request.device = static_cast<u32>(id);

        request.generation = generation;

        request.cursor = cursor;

        CopyFolder(request, folder);



        const bool isCalled = CallMonitor(BrokerOf(id), request, batch);

        return ResultOf(isCalled, batch, generation);

    }



    void AbandonListing(const DeviceId id)

    {

        if (!IsServedByMonitor(id)) return;



        monitor_request request = {};

        request.command = MONITOR_COMMAND_CLOSE;

        request.device = static_cast<u32>(id);



        static monitor_batch reply;

        (void)CallMonitor(BrokerOf(id), request, reply);

    }

}

