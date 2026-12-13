#pragma once

#include "Core/Types.h"
#include "Platform/Event.h"

#include <span>

#include <sifrpc.h>

namespace Platform
{
    inline constexpr usize BROKER_REQUEST_BYTES = 320;
    inline constexpr usize BROKER_REPLY_BYTES = 4096;

    enum class CallResult : u8
    {
        OK,
        TIMED_OUT,
        UNAVAILABLE,
    };

    struct BrokerCall
    {
        u32 Command = 0;
        const void* Request = nullptr;
        usize RequestSize = 0;
        void* Reply = nullptr;
        usize ReplySize = 0;
        u32 TimeoutMilliseconds = 0;
    };

    // One broker serves one RPC server on the IOP. A SIF client allows one call at a time, thus the broker thread makes
    // the calls in turn. The call is asynchronous: the broker thread sleeps until the IOP answers or the time ends.
    // A server that does not answer in time is quarantined, and every later call returns `UNAVAILABLE`. The quarantine
    // ends when the late reply arrives.
    class Broker
    {
    public:
        // Starts the broker thread. `stack` must stay valid while the thread runs. Returns false if the thread did not
        // start.
        [[nodiscard]] bool Start(u32 serverId, std::span<u8> stack);

        // One thread calls this function. The thread waits until the reply is in `call.Reply`, or the time ends.
        [[nodiscard]] CallResult Call(const BrokerCall& call);

        [[nodiscard]] bool IsQuarantined() const { return _isQuarantined; }

    private:
        static void Run(void* argument);
        static void OnEnd(void* argument);
        static void OnTimeout(s32 alarmId, u16 time, void* argument);

        void Serve();
        bool Bind();
        CallResult Perform();

        alignas(64) SifRpcClientData_t _client = {};
        alignas(64) u8 _send[BROKER_REQUEST_BYTES] = {};
        alignas(64) u8 _reply[BROKER_REPLY_BYTES] = {};

        Event _requested;
        Event _answered;

        u32 _serverId = 0;
        i32 _wake = -1;
        BrokerCall _pending;
        CallResult _result = CallResult::UNAVAILABLE;

        // The interrupt handlers write these flags. The broker thread reads them after the wake.
        volatile bool _isEnded = false;
        volatile u32 _chunksLeft = 0;
        volatile i32 _alarm = -1;
        volatile bool _isQuarantined = false;
        volatile bool _isBound = false;
    };
}
