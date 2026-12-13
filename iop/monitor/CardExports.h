#pragma once

#include <stdint.h>

// The only version of the library "mcman" that the export table check accepts. It is version 1.1 of `rom0:MCMAN`.
#define MONITOR_MCMAN_VERSION 0x101u
#define MONITOR_MCMAN_ORDINAL_FREE_CLUSTERS 38u
#define MONITOR_MCMAN_ORDINAL_CARD_TYPE 39u

// Reads a table entry: `table[n]` is the address of ordinal `n`. `version` is the version that the table shows. Returns 1
// if the table is long enough, shows `MONITOR_MCMAN_VERSION` and has real functions at the two ordinals. An entry is
// not a real function if it is 0 or if it equals the entry of ordinal 1, which is the stub of an unused ordinal.
// `free_clusters` and `card_type` get the addresses only if the result is 1.
int monitor_check_card_exports(uint16_t version, const uint32_t* table, uint32_t* free_clusters, uint32_t* card_type);

typedef int (*monitor_card_query)(int port, int slot);

// The free space of the card in `port` in KiB, or `MONITOR_FREE_UNKNOWN`. The function calls `get_free` only if
// `get_type` shows a PS2 card.
uint32_t monitor_query_free_kib(monitor_card_query get_type, monitor_card_query get_free, uint32_t port);

// The library "ioman" of the console ROM exports `AddDrv` and `DelDrv` at these ordinals.
#define MONITOR_IOMAN_MAJOR_VERSION 1u
#define MONITOR_IOMAN_ORDINAL_ADD_DRV 20u
#define MONITOR_IOMAN_ORDINAL_DEL_DRV 21u

// Returns 1 if the major version of the table is `MONITOR_IOMAN_MAJOR_VERSION` and the two ordinals hold different
// functions. A table of another major version or with an empty entry is not safe to change.
int monitor_check_ioman_exports(uint16_t version, const uint32_t* table);
