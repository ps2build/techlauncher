#pragma once

#include "Core/Types.h"

namespace Platform
{
    // A signal from one thread to another. The wait blocks the thread and does not use the CPU.
    // Signals do not add up: one wait takes all signals that came before it.
    class Event
    {
    public:
        Event();
        ~Event();
        Event(const Event&) = delete;
        Event& operator=(const Event&) = delete;

        void Signal();
        void Wait();

        // Removes a signal that no thread took.
        void Reset();

    private:
        void Create();

        i32 _semaphore = -1;
    };
}
