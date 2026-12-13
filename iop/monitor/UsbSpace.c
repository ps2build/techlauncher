#include "irx_imports.h"

#include "CardExports.h"
#include "DeviceState.h"
#include "LibraryTable.h"
#include "UsbExports.h"
#include "UsbSpace.h"

#include <stddef.h>
#include <usbhdfsd-common.h>

#define MASS_NAME "mass"

// The driver of "mass" adds the extended operations to the table of operations. `devctl` is the entry 23. A driver
// without this flag in its type has the short table.
#define DEVICE_TYPE_FSEXT 0x10000000u
#define OPS_INDEX_DEVCTL 23u

_Static_assert(offsetof(iop_device_ops_t, chstat) == 16 * sizeof(void*), "ops");

struct usb_file
{
    int mode;
    int unit;
    const iop_device_t* device;
    void* privdata;
};

typedef int (*add_drv_function)(iop_device_t* device);
typedef int (*devctl_function)(struct usb_file* file, const char* name, int command, void* argument,
                               unsigned int argument_bytes, void* buffer, unsigned int buffer_bytes);

static add_drv_function original_add_drv = NULL;
static const iop_device_t* volatile mass_device = NULL;
static uint32_t* ioman_table = NULL;
static volatile int is_installed = 0;

static int add_drv_hook(iop_device_t* const device)
{
    if (device != NULL && device->name != NULL && strcmp(device->name, MASS_NAME) == 0) mass_device = device;

    return original_add_drv(device);
}

int usb_space_install(void)
{
    uint16_t version = 0;
    uint32_t* const table = (uint32_t*)monitor_find_library("ioman", MONITOR_IOMAN_VERSION, &version);
    if (table == NULL || !monitor_check_ioman_exports(version, table)) return 0;

    original_add_drv = (add_drv_function)table[MONITOR_IOMAN_ORDINAL_ADD_DRV];
    table[MONITOR_IOMAN_ORDINAL_ADD_DRV] = (uint32_t)add_drv_hook;
    ioman_table = table;
    is_installed = 1;
    return 1;
}

void usb_space_uninstall(void)
{
    if (!is_installed) return;

    ioman_table[MONITOR_IOMAN_ORDINAL_ADD_DRV] = (uint32_t)original_add_drv;
    is_installed = 0;
    mass_device = NULL;
}

int usb_space_is_registered(void)
{
    return !is_installed || mass_device != NULL;
}

uint32_t usb_space_read(void)
{
    const iop_device_t* const device = mass_device;
    if (device == NULL || device->ops == NULL || (device->type & DEVICE_TYPE_FSEXT) == 0) return MONITOR_FREE_UNKNOWN;

    const devctl_function devctl = ((const devctl_function*)device->ops)[OPS_INDEX_DEVCTL];
    if (devctl == NULL) return MONITOR_FREE_UNKNOWN;

    struct usb_file file = {0};
    file.device = device;

    uint64_t bytes = 0;
    const int result = devctl(&file, MASS_NAME ":", USBMASS_DEVCTL_GET_FREE_SIZE, NULL, 0, &bytes, sizeof bytes);

    return monitor_kib_of_bytes(result, bytes);
}
