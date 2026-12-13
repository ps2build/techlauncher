#pragma once

#include "Storage/Device.h"

#include "Protocol.h"

#include <string_view>

namespace Storage
{
    // The worker thread calls this function after the memory card and USB modules are on the IOP. It loads the IOP
    // monitor, starts one broker for each of its RPC servers and gives the monitor the address of the status table.
    // Returns false if the monitor does not run. The devices stay absent then.
    [[nodiscard]] bool StartMonitor();

    [[nodiscard]] bool IsMonitorRunning();

    // True if the IOP monitor runs and serves the device. A device that the monitor does not watch uses the C library.
    [[nodiscard]] bool IsServedByMonitor(DeviceId id);

    // The worker thread calls this function about once each second. It logs the state changes. About every 10 s it asks
    // the IOP monitor to read the free space of the memory cards and waits for the answer. The worker does no memory
    // card operation during the wait.
    void ServiceMonitor();

    // The worker thread calls this function in each tick, before any device work. If a free space request timed out on
    // the EE, the function holds until the IOP has ended it. A launch ends the hold early, and the next tick holds
    // again. The hold stops after 12 s. The call does nothing if no request is late.
    void ServiceLateSize();

    // The frame thread calls this function before the worker starts. The device "host:" is registered if `program` is a
    // path on it. The device is not probed. A path on "host:" is never opened to test it, because the open can wait
    // without end if no host answers.
    void NoteBootProgram(const char* program);

    // The worker thread calls this function when a read of a file on "host:" shows that the device is not on the IOP.
    // The device is absent after that.
    void NoteHostUnavailable();

    // Reads the status table without a call to the IOP. Any thread can call this function.
    [[nodiscard]] DeviceState StateOf(DeviceId id);

    // True if the rail shows the device: an optional device only while it is readable.
    [[nodiscard]] bool IsListed(DeviceId id);

    // The free space of a readable memory card or USB device. Returns false if the monitor did not read it. The poll
    // thread of the IOP reads the space when the worker asks for it. Any thread can call this function.
    [[nodiscard]] bool FreeBytesOf(DeviceId id, u64& bytes);

    enum class BatchResult : u8
    {
        OK,

        // The device did not open the folder, or the monitor refused the request.
        FAILED,

        // The device or its broker is quarantined, or the monitor does not run.
        UNAVAILABLE,
    };

    // The worker thread calls this function. It reads the next batch of entries of a folder. `cursor` is the number of
    // entries that earlier batches of the same listing carried. The broker thread makes the call, the worker waits.
    [[nodiscard]] BatchResult ReadBatch(DeviceId id, std::string_view folder, u32 generation, u32 cursor,
                                        monitor_batch& batch);

    // The worker thread calls this function. It tells the monitor to close the folder that a listing left open.
    void AbandonListing(DeviceId id);
}
