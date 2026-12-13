#include "Storage/Retry.h"

namespace Storage
{
    void Retry::Fail()
    {
        _failures++;
        _isWaiting = true;
        _hasDeviceLeft = false;

        _waitTicks = RETRY_FIRST_TICKS;
        for (u32 i = 1; i < _failures && _waitTicks < RETRY_MAX_TICKS; i++)
        {
            _waitTicks *= 2;
        }

        if (_waitTicks > RETRY_MAX_TICKS) _waitTicks = RETRY_MAX_TICKS;
    }

    void Retry::Clear()
    {
        _isWaiting = false;
        _hasDeviceLeft = false;
        _failures = 0;
        _waitTicks = 0;
    }

    bool Retry::IsDue(const bool isDeviceKnown, const bool isDeviceReady)
    {
        if (!_isWaiting) return true;

        if (isDeviceKnown && !isDeviceReady) _hasDeviceLeft = true;
        if (_waitTicks > 0) _waitTicks--;

        const bool isDeviceUsable = !isDeviceKnown || isDeviceReady;
        const bool isWaitOver = _waitTicks == 0 || _hasDeviceLeft;
        if (!isDeviceUsable || !isWaitOver) return false;

        _isWaiting = false;
        return true;
    }
}
