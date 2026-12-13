#include "Platform/Event.h"

#include "Core/Log.h"

#include <kernel.h>

namespace Platform
{
    Event::Event()
    {
        Create();
    }

    Event::~Event()
    {
        if (_semaphore >= 0) DeleteSema(_semaphore);
    }

    void Event::Create()
    {
        ee_sema_t description = {};
        description.max_count = 1;
        description.init_count = 0;

        _semaphore = CreateSema(&description);
        if (_semaphore < 0) Core::Log("Event: Failed to create a semaphore (%d)", static_cast<int>(_semaphore));
    }

    void Event::Signal()
    {
        SignalSema(_semaphore);
    }

    void Event::Wait()
    {
        WaitSema(_semaphore);
    }

    void Event::Reset()
    {
        if (_semaphore >= 0) DeleteSema(_semaphore);

        Create();
    }
}
