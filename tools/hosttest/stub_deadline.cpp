#include "Platform/Deadline.h"

namespace Platform
{
    u32 ReadCycleCount()
    {
        return 0;
    }
}

#include "Platform/Lock.h"
#include "Platform/Pad.h"

namespace Platform
{
    Lock::Lock() {}
    Lock::~Lock() {}
    void Lock::Acquire() {}
    void Lock::Release() {}
    void SetConfirmButton(Button) {}
}
