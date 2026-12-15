#pragma once

#include <stdint.h>

// Looks up the export table of the library `name` with the version `version` in `LOADCORE`. Returns the address of the
// first entry, or NULL if the library is not there. `found_version` gets the version that the table shows.
const uint32_t* monitor_find_library(const char* name, uint16_t version, uint16_t* found_version);
