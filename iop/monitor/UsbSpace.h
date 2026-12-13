#pragma once

#include <stdint.h>

// Replaces `AddDrv` of the ROM `ioman` with a function that records the device "mass" and calls the original. Call
// this function before the module that adds the device starts. Returns 1 if the replacement is in place. If it returns
// 0, `usb_space_read` returns `MONITOR_FREE_UNKNOWN`.
int usb_space_install(void);

// The free space of the volume "mass:" in KiB, or `MONITOR_FREE_UNKNOWN`. The device call takes the lock of the file
// system driver, thus the call waits for a file operation of the driver.
uint32_t usb_space_read(void);
