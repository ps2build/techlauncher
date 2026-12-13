#include "Platform/Deadline.h"

namespace Platform
{
    u32 ReadCycleCount()
    {
        u32 count = 0;
        __asm__ volatile("mfc0 %0, $9" : "=r"(count));
        return count;
    }
}
