#include "irx_imports.h"

#include "CardExports.h"
#include "CardSpace.h"
#include "DeviceState.h"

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

static monitor_card_query get_free_clusters = NULL;
static monitor_card_query get_card_type = NULL;

static const uint32_t* find_table(void)
{
    static struct library_key key = {NULL, NULL, MONITOR_MCMAN_VERSION, 0, "mcman"};

    int old_state = 0;
    CpuSuspendIntr(&old_state);
    const void* const table = QueryLibraryEntryTable((iop_library_t*)&key);
    CpuResumeIntr(old_state);

    return table;
}

int card_space_resolve(void)
{
    const uint32_t* const table = find_table();
    if (table == NULL) return 0;

    // The export table has its version 12 bytes before the first entry.
    const uint16_t version = ((const uint16_t*)table)[-(int)VERSION_WORDS_BEFORE_TABLE];

    uint32_t free_clusters = 0;
    uint32_t card_type = 0;
    if (!monitor_check_card_exports(version, table, &free_clusters, &card_type)) return 0;

    get_free_clusters = (monitor_card_query)free_clusters;
    get_card_type = (monitor_card_query)card_type;
    return 1;
}

uint32_t card_space_read(const uint32_t port)
{
    if (get_card_type == NULL || get_free_clusters == NULL) return MONITOR_FREE_UNKNOWN;

    return monitor_query_free_kib(get_card_type, get_free_clusters, port);
}
