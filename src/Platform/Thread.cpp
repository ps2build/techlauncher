#include "Platform/Thread.h"

#include "Core/Log.h"

#include <delaythread.h>
#include <kernel.h>

namespace Platform
{
    void SetCurrentPriority(const i32 priority)
    {
        ChangeThreadPriority(GetThreadId(), priority);
    }

    i32 StartThread(const ThreadEntry entry, void* const argument, const std::span<u8> stack, const i32 priority)
    {
        ee_thread_t description = {};
        description.func = reinterpret_cast<void*>(entry);
        description.stack = stack.data();
        description.stack_size = static_cast<int>(stack.size());
        description.gp_reg = &_gp;
        description.initial_priority = priority;

        const i32 id = CreateThread(&description);
        if (id < 0)
        {
            Core::Log("Thread: Failed to create a thread (%d)", static_cast<int>(id));
            return NO_THREAD;
        }

        ::StartThread(id, argument);
        return id;
    }

    void StopThread(const i32 thread)
    {
        TerminateThread(thread);
        DeleteThread(thread);
    }

    void SleepMilliseconds(const u32 milliseconds)
    {
        DelayThread(static_cast<int>(milliseconds * 1000));
    }
}
