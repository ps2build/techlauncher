#include "UsbExports.h"

int monitor_check_ioman_exports(const uint16_t version, const uint32_t* const table)
{
    if ((version >> 8) != MONITOR_IOMAN_MAJOR_VERSION) return 0; // not the verified major version

    const uint32_t add_drv = table[MONITOR_IOMAN_ORDINAL_ADD_DRV];
    const uint32_t del_drv = table[MONITOR_IOMAN_ORDINAL_DEL_DRV];

    return add_drv != 0 && del_drv != 0 && add_drv != del_drv;
}
