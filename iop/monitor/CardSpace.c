#include "irx_imports.h"

#include "CardExports.h"
#include "CardSpace.h"
#include "DeviceState.h"
#include "LibraryTable.h"

static monitor_card_query get_free_clusters = NULL;
static monitor_card_query get_card_type = NULL;

int card_space_resolve(void)
{
    uint16_t version = 0;
    const uint32_t* const table = monitor_find_library("mcman", MONITOR_MCMAN_VERSION, &version);
    if (table == NULL) return 0;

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
