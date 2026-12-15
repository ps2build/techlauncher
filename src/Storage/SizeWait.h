#pragma once

#include "Core/Types.h"

#include "Protocol.h"

namespace Storage
{
    // The IOP does not start a request that is older than `MONITOR_REFRESH_WINDOW_MS`. This limit is longer, thus a
    // request that did not start is not alive on the IOP when the limit ends.
    inline constexpr u32 SIZE_START_LIMIT_MS = 2000;

    // The limit for a started query. It is the limit of a device operation.
    inline constexpr u32 SIZE_DONE_LIMIT_MS = 12000;

    enum class SizeWaitResult : u8
    {
        WAITING,

        // The IOP ended the query of the request. The device is free.
        DONE,

        // The IOP did not start the request in `SIZE_START_LIMIT_MS`. The request is not alive.
        NOT_STARTED,

        // The IOP started the request but did not end it in `SIZE_DONE_LIMIT_MS`.
        TOO_LONG,
    };

    struct SizeWait
    {
        u32 Token = 0;
        bool IsStarted = false;
        u32 StartedAtMs = 0;
    };

    // Looks at the slot after `waitedMs` of waiting. Only the token of the wait matches: the answer to an earlier
    // request does not end this wait.
    [[nodiscard]] SizeWaitResult StepSizeWait(SizeWait& wait, const monitor_slot& slot, u32 waitedMs);

    // The next token for a request. The value 0 is not a valid token.
    [[nodiscard]] u32 NextSizeToken(u32 previous);
}
