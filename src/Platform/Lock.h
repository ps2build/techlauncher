#pragma once

#include "Core/Types.h"

namespace Platform
{
    // A lock for short sections between threads. Do not hold it during device I/O.
    class Lock
    {
    public:
        Lock();
        ~Lock();
        Lock(const Lock&) = delete;
        Lock& operator=(const Lock&) = delete;

        void Acquire();
        void Release();

    private:
        i32 _semaphore = -1;
    };

    // Holds a `Lock` from the construction to the end of the scope.
    class ScopedLock
    {
    public:
        explicit ScopedLock(Lock& lock) : _lock(lock) { _lock.Acquire(); }
        ~ScopedLock() { _lock.Release(); }
        ScopedLock(const ScopedLock&) = delete;
        ScopedLock& operator=(const ScopedLock&) = delete;

    private:
        Lock& _lock;
    };
}
