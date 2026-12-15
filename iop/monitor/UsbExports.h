#pragma once

#include <stdint.h>

// The only major version of the library "ioman" that the export table check accepts. The ROM `ioman` has version 1.x.
#define MONITOR_IOMAN_VERSION 0x101u
#define MONITOR_IOMAN_MAJOR_VERSION 1u

// The library "ioman" of the console ROM exports `AddDrv` and `DelDrv` at these ordinals.
#define MONITOR_IOMAN_ORDINAL_ADD_DRV 20u
#define MONITOR_IOMAN_ORDINAL_DEL_DRV 21u

// The library "bdm" of the launcher has version 1.1. It exports `bdm_connect_fs` at this ordinal.
#define MONITOR_BDM_VERSION 0x101u
#define MONITOR_BDM_ORDINAL_CONNECT_FS 6u

// Returns 1 if the major version of the table is `MONITOR_IOMAN_MAJOR_VERSION` and the two ordinals hold different
// functions. A table of another major version or with an empty entry is not safe to change.
int monitor_check_ioman_exports(uint16_t version, const uint32_t* table);
