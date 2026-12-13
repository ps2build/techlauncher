#include "Platform/Lock.h"

#include "Core/Log.h"

#include <kernel.h>

namespace Platform
{
    Lock::Lock()
    {
        ee_sema_t description = {};
        description.max_count = 1;
        description.init_count = 1;

        _semaphore = CreateSema(&description);
        if (_semaphore < 0) Core::Log("Lock: Failed to create a semaphore (%d)", static_cast<int>(_semaphore));
    }

    Lock::~Lock()
    {
        if (_semaphore >= 0) DeleteSema(_semaphore);
    }

    void Lock::Acquire()
    {
        WaitSema(_semaphore);
    }

    void Lock::Release()
    {
        SignalSema(_semaphore);
    }
}
