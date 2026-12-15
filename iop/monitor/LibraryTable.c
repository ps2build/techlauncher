#include "irx_imports.h"

#include "LibraryTable.h"

#include <stddef.h>

struct library_key
{
    void* prev;
    void* caller;
    uint16_t version;
    uint16_t flags;
    char name[8];
};

_Static_assert(offsetof(struct library_key, version) == offsetof(iop_library_t, version), "version");
_Static_assert(offsetof(struct library_key, name) == offsetof(iop_library_t, name), "name");

#define VERSION_WORDS_BEFORE_TABLE 6u

const uint32_t* monitor_find_library(const char* const name, const uint16_t version, uint16_t* const found_version)
{
    static struct library_key key;

    memset(&key, 0, sizeof key);
    key.version = version;
    strncpy(key.name, name, sizeof key.name);

    int old_state = 0;
    CpuSuspendIntr(&old_state);
    const uint32_t* const table = QueryLibraryEntryTable((iop_library_t*)&key);
    CpuResumeIntr(old_state);

    if (table == NULL) return NULL;

    // The export table has its version 12 bytes before the first entry.
    *found_version = ((const uint16_t*)table)[-(int)VERSION_WORDS_BEFORE_TABLE];
    return table;
}
