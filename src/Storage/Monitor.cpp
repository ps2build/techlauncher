#include "Storage/Monitor.h"



#include "Core/Log.h"

#include "Platform/Broker.h"
#include "Platform/Deadline.h"

#include "Platform/Iop.h"
#include "Platform/Lock.h"
#include "Platform/Thread.h"


#include "Storage/MonitorTable.h"
#include "Storage/SizeWait.h"
#include "Storage/Worker.h"

#include "Storage/Path.h"



#include <cstring>



#include <sifcmd.h>



namespace Storage

{

    namespace

    {

        // The worker calls `ServiceMonitor` once each second.

        constexpr u32 SIZE_REFRESH_CALLS = 10;

        constexpr u32 BYTES_PER_KIB = 1024;

        constexpr u32 SIZE_POLL_MILLISECONDS = 20;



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



        // The frame thread and the worker read the table. The lock makes the update of `snapshot` one step.
        Platform::Lock snapshotLock;
        monitor_table snapshot;

        // Only the worker writes these tables.
        DeviceState logged[DEVICE_COUNT] = {};

        u32 callsSinceSize[DEVICE_COUNT] = {};

        u32 sizeToken = 0;

        // The free space request that timed out on the EE and that the worker did not wait for yet. The token 0 shows
        // that there is none. Only the worker thread uses it.
        struct LateSize
        {
            DeviceId Id = DeviceId::MEMORY_CARD_1;
            u32 Token = 0;
        };

        LateSize lateSize;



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



        // A table that is not complete leaves the last complete table in the snapshot.
        monitor_slot ReadSlot(const DeviceId id)
        {
            monitor_table fresh;
            const bool isComplete = ReadTable(UncachedTable(), fresh);

            const Platform::ScopedLock scope(snapshotLock);
            if (isComplete) snapshot = fresh;

            return snapshot.slots[static_cast<usize>(id)];
        }

        DeviceState ReadState(const DeviceId id)
        {
            if (!IsMonitored(id)) return isHostRegistered && !isHostUnavailable ? DeviceState::READY : DeviceState::ABSENT;

            const u8 state = ReadSlot(id).state;
            return state < static_cast<u8>(DeviceState::COUNT) ? static_cast<DeviceState>(state) : DeviceState::ABSENT;
        }



        Platform::CallResult CallBroker(Platform::Broker& broker, const monitor_request& request, monitor_batch& reply)
        {
            Platform::BrokerCall call;
            call.Command = request.command;
            call.Request = &request;
            call.RequestSize = sizeof(request);
            call.Reply = &reply;
            call.ReplySize = sizeof(reply);
            call.TimeoutMilliseconds = CALL_TIMEOUT_MILLISECONDS;

            return broker.Call(call);
        }

        bool CallMonitor(Platform::Broker& broker, const monitor_request& request, monitor_batch& reply)
        {
            return CallBroker(broker, request, reply) == Platform::CallResult::OK;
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



            callsSinceSize[index] = SIZE_REFRESH_CALLS;

        }



        Platform::CallResult RequestSize(const DeviceId id, const u32 token)
        {
            monitor_request request = {};
            request.command = MONITOR_COMMAND_REFRESH_SIZE;
            request.device = static_cast<u32>(id);
            request.size_token = token;

            static monitor_batch reply;
            return CallBroker(cardBroker, request, reply);
        }

        // The IOP reads the free space in the poll thread of the device. The worker does no operation on the device
        // until the IOP has ended the query of this request, or the request is not alive on the IOP. Returns true if
        // the IOP ended the query.
        bool WaitForSize(const DeviceId id, const u32 token)
        {
            SizeWait wait;
            wait.Token = token;

            Platform::Stopwatch clock;

            for (;;)
            {
                const u32 waitedMs = static_cast<u32>(clock.ElapsedMilliseconds());
                const SizeWaitResult result = StepSizeWait(wait, ReadSlot(id), waitedMs);
                if (result == SizeWaitResult::DONE) return true;

                if (result != SizeWaitResult::WAITING)
                {
                    Core::Log("Storage: %s did not answer the free space request", Describe(id).Label);
                    return false;
                }

                Platform::SleepMilliseconds(SIZE_POLL_MILLISECONDS);
            }
        }

        // A request that timed out on the EE can still reach the IOP. The worker does no device operation until the
        // broker has the late reply, and then it waits for the request. A launch or the hold limit ends the hold early.
        // Returns true if the hold is over.
        bool HoldForLateReply()
        {
            Platform::Stopwatch clock;

            while (cardBroker.IsQuarantined())
            {
                if (IsWorkerPauseRequested()) return false;

                if (clock.ElapsedMilliseconds() >= SIZE_DONE_LIMIT_MS)
                {
                    Core::Log("Storage: The card broker did not return the late free space reply");
                    lateSize.Token = 0;
                    return false;
                }

                Platform::SleepMilliseconds(SIZE_POLL_MILLISECONDS);
            }

            return true;
        }

        // The free space of a USB volume is first read by the IOP, after the volume was idle. A request before that
        // gets no figure, and the worker does not wait for it.
        bool IsSizeRequestUseful(const DeviceId id)
        {
            if (Describe(id).CardPort >= 0) return true;

            u64 bytes = 0;
            return FreeBytesOf(id, bytes);
        }

        void RefreshSize(const DeviceId id)
        {
            const usize index = static_cast<usize>(id);
            if (!IsMonitored(id) || !IsReadable(logged[index])) return;

            callsSinceSize[index]++;
            if (callsSinceSize[index] < SIZE_REFRESH_CALLS) return;

            callsSinceSize[index] = 0;
            if (!IsSizeRequestUseful(id)) return;

            lateSize.Token = 0;
            sizeToken = NextSizeToken(sizeToken);

            const Platform::CallResult result = RequestSize(id, sizeToken);
            if (result == Platform::CallResult::OK) WaitForSize(id, sizeToken);

            if (result != Platform::CallResult::TIMED_OUT) return;

            lateSize = {id, sizeToken};
            ServiceLateSize();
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



    void ServiceLateSize()
    {
        if (lateSize.Token == 0 || !HoldForLateReply()) return;

        WaitForSize(lateSize.Id, lateSize.Token);
        lateSize.Token = 0;
    }

    void ServiceMonitor()
    {
        for (usize i = 0; i < DEVICE_COUNT; i++)
        {
            if (lateSize.Token != 0) return;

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



    bool FreeBytesOf(const DeviceId id, u64& bytes)

    {

        if (!IsMonitored(id)) return false;

        const monitor_slot slot = ReadSlot(id);
        const bool isKnown = slot.free_kib != MONITOR_FREE_UNKNOWN && slot.state < static_cast<u8>(DeviceState::COUNT) &&
                             IsReadable(static_cast<DeviceState>(slot.state));
        if (!isKnown) return false;

        bytes = static_cast<u64>(slot.free_kib) * BYTES_PER_KIB;
        return true;

    }



    bool FreshFreeBytesOf(const DeviceId id, u64& bytes)
    {
        u64 known = 0;
        if (!IsServedByMonitor(id) || !FreeBytesOf(id, known)) return false;

        if (lateSize.Token != 0) return false;

        sizeToken = NextSizeToken(sizeToken);

        const Platform::CallResult result = RequestSize(id, sizeToken);
        if (result == Platform::CallResult::TIMED_OUT) lateSize = {id, sizeToken};
        if (result != Platform::CallResult::OK || !WaitForSize(id, sizeToken)) return false;

        return FreeBytesOf(id, bytes);
    }

    void RequestFreeSpaceRefresh(const DeviceId id)
    {
        if (!IsMonitored(id)) return;

        callsSinceSize[static_cast<usize>(id)] = SIZE_REFRESH_CALLS;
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

