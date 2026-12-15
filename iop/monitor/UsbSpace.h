#pragma once

#include <stdint.h>

// Replaces `AddDrv` of the ROM `ioman` with a function that records the device "mass" and calls the original. Replaces
// `bdm_connect_fs` with a function that lets the monitor read each volume before the driver mounts it. Call this
// function after the module "bdm" and before the module of the file system driver. Returns 1 if the replacement is in place. If it
// returns 0, `usb_space_read` returns `MONITOR_FREE_UNKNOWN`.
int usb_space_install(void);

// Puts the original functions back. Call this function if the monitor does not stay resident.
void usb_space_uninstall(void);

// Returns 1 if a path on "mass:" is known to the file service. Returns 0 only if the replacement is in place and the
// driver did not add the device yet. A call on a device that is not added gives the log line "Unknown device".
int usb_space_is_registered(void);

// The free space of the volume "mass:" in KiB, or `MONITOR_FREE_UNKNOWN`. The device call takes the lock of the file
// system driver, thus the call waits for a file operation of the driver. The free space of a volume that needs a long
// read for it is always unknown, see `monitor_is_free_space_quick`.
uint32_t usb_space_read(void);
