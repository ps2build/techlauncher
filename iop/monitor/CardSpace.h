#pragma once

#include <stdint.h>

// Looks up the free space functions of the library "mcman" in `LOADCORE`. Returns 1 if the library has the verified
// version and the functions. If it returns 0, `card_space_read` returns `MONITOR_FREE_UNKNOWN`.
int card_space_resolve(void);

// The free space of a memory card in KiB, or `MONITOR_FREE_UNKNOWN`. These functions of `MCMAN` do not take its io
// semaphore, thus the EE must not use the card while this function runs.
uint32_t card_space_read(uint32_t port);
