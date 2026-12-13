#include "Platform/Broker.h"

#include "Core/Log.h"
#include "Platform/Thread.h"

#include <cstring>

#include <kernel.h>

namespace Platform
{
    namespace
    {
        constexpr u32 BIND_ATTEMPTS = 100;
        constexpr u32 BIND_PAUSE_MILLISECONDS = 50;

        // One alarm tick is one horizontal scan line, about 15.7 kHz. The alarm time is 16 bits.
        constexpr u32 ALARM_TICKS_PER_MILLISECOND = 16;
        constexpr u32 ALARM_MAX_MILLISECONDS = 0xFFFF / ALARM_TICKS_PER_MILLISECOND;

        i32 CreateWakeSemaphore()
        {
            ee_sema_t description = {};
            description.max_count = 1;
            description.init_count = 0;

            return CreateSema(&description);
        }
    }

    bool Broker::Start(const u32 serverId, const std::span<u8> stack)
    {
        _serverId = serverId;
        _wake = CreateWakeSemaphore();
        if (_wake < 0)
        {
            Core::Log("Broker: Failed to create a semaphore (%d)", static_cast<int>(_wake));
            return false;
        }

        return StartThread(Run, this, stack, WORKER_PRIORITY - 5) != NO_THREAD;
    }

    CallResult Broker::Call(const BrokerCall& call)
    {
        if (_isQuarantined) return CallResult::UNAVAILABLE;
        if (call.RequestSize > BROKER_REQUEST_BYTES || call.ReplySize > BROKER_REPLY_BYTES) return CallResult::UNAVAILABLE;

        _pending = call;
        std::memcpy(_send, call.Request, call.RequestSize);
        _requested.Signal();
        _answered.Wait();

        if (_result == CallResult::OK) std::memcpy(call.Reply, _reply, call.ReplySize);

        return _result;
    }

    void Broker::Run(void* const argument)
    {
        static_cast<Broker*>(argument)->Serve();
    }

    void Broker::OnEnd(void* const argument)
    {
        iSignalSema(static_cast<Broker*>(argument)->_wake);
    }

    void Broker::OnTimeout(s32, u16, void* const argument)
    {
        Broker* const broker = static_cast<Broker*>(argument);

        broker->_isTimedOut = true;
        iSignalSema(broker->_wake);
    }

    bool Broker::Bind()
    {
        for (u32 attempt = 0; attempt < BIND_ATTEMPTS; attempt++)
        {
            if (SifBindRpc(&_client, static_cast<int>(_serverId), 0) >= 0 && _client.server != nullptr) return true;

            SleepMilliseconds(BIND_PAUSE_MILLISECONDS);
        }

        return false;
    }

    void Broker::Serve()
    {
        _isBound = Bind();
        if (!_isBound)
        {
            Core::Log("Broker: Failed to bind server %08x", static_cast<unsigned>(_serverId));
            _isQuarantined = true;
        }

        for (;;)
        {
            _requested.Wait();

            _result = _isQuarantined ? CallResult::UNAVAILABLE : Perform();
            _answered.Signal();
        }
    }

    CallResult Broker::Perform()
    {
        const u32 timeout = _pending.TimeoutMilliseconds < ALARM_MAX_MILLISECONDS ? _pending.TimeoutMilliseconds
                                                                                   : ALARM_MAX_MILLISECONDS;

        while (PollSema(_wake) >= 0)
        {
        }

        _isTimedOut = false;
        SifWriteBackDCache(_send, BROKER_REQUEST_BYTES);
        SifWriteBackDCache(_reply, BROKER_REPLY_BYTES);

        const s32 alarm = SetAlarm(static_cast<u16>(timeout * ALARM_TICKS_PER_MILLISECOND), OnTimeout, this);
        const int started = SifCallRpc(&_client, static_cast<int>(_pending.Command), SIF_RPC_M_NOWAIT, _send,
                                       static_cast<int>(_pending.RequestSize), _reply, static_cast<int>(_pending.ReplySize),
                                       OnEnd, this);
        if (started < 0)
        {
            ReleaseAlarm(alarm);
            return CallResult::UNAVAILABLE;
        }

        WaitSema(_wake);

        if (_isTimedOut)
        {
            Core::Log("Broker: Server %08x did not answer, quarantined", static_cast<unsigned>(_serverId));
            _isQuarantined = true;
            return CallResult::TIMED_OUT;
        }

        ReleaseAlarm(alarm);
        SifWriteBackDCache(_reply, BROKER_REPLY_BYTES);
        return CallResult::OK;
    }
}
