#pragma once

namespace Storage
{
    // Starts the one thread that does all device work. The frame thread never waits for a device.
    // Call this function again after `StopWorker` to start a new worker.
    void StartWorker();

    // Ends the worker thread. Do not call this function while the worker does device work: call `PauseWorker` first.
    void StopWorker();

    // Blocks the calling thread until the worker is idle and does no device work. Only a launch must wait here.
    void PauseWorker();

    void ResumeWorker();

    // True when the worker has loaded the memory card and USB modules. The loads run on the worker thread, after the
    // first frame. Until then the devices are not ready.
    [[nodiscard]] bool IsWorkerBooted();

    // True while a launch waits for the worker. Long work on the worker thread ends at the next safe point if this is
    // true.
    [[nodiscard]] bool IsWorkerPauseRequested();
}
