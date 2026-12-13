#include "CardExports.h"

#include "DeviceState.h"

#define STUB_ORDINAL 1u

int monitor_check_card_exports(const uint16_t version, const uint32_t* const table, uint32_t* const free_clusters,
                               uint32_t* const card_type)
{
    if (version != MONITOR_MCMAN_VERSION) return 0; // not the verified version

    for (uint32_t ordinal = 0; ordinal <= MONITOR_MCMAN_ORDINAL_CARD_TYPE; ordinal++)
    {
        if (table[ordinal] == 0) return 0; // the table ends before the ordinals
    }

    const uint32_t stub = table[STUB_ORDINAL];
    const uint32_t clusters = table[MONITOR_MCMAN_ORDINAL_FREE_CLUSTERS];
    const uint32_t type = table[MONITOR_MCMAN_ORDINAL_CARD_TYPE];
    if (clusters == stub || type == stub || clusters == type) return 0;

    *free_clusters = clusters;
    *card_type = type;
    return 1;
}

uint32_t monitor_query_free_kib(const monitor_card_query get_type, const monitor_card_query get_free,
                                const uint32_t port)
{
    const int type = get_type((int)port, 0);
    if (type != MONITOR_CARD_TYPE_PS2) return MONITOR_FREE_UNKNOWN;

    return monitor_free_kib(type, get_free((int)port, 0));
}

int monitor_check_ioman_exports(const uint16_t version, const uint32_t* const table)
{
    if ((version >> 8) != MONITOR_IOMAN_MAJOR_VERSION) return 0; // not the verified major version

    const uint32_t add_drv = table[MONITOR_IOMAN_ORDINAL_ADD_DRV];
    const uint32_t del_drv = table[MONITOR_IOMAN_ORDINAL_DEL_DRV];

    return add_drv != 0 && del_drv != 0 && add_drv != del_drv;
}
