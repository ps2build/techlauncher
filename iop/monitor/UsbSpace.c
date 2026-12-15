#include "irx_imports.h"

#include "CardExports.h"
#include "DeviceState.h"
#include "LibraryTable.h"
#include "UsbExports.h"
#include "UsbSpace.h"
#include "UsbVolume.h"

#include <stddef.h>
#include <usbhdfsd-common.h>

#define MASS_NAME "mass"
#define FAT_NAME "fatfs"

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
typedef void (*connect_fs_function)(struct file_system* fs);
typedef int (*devctl_function)(struct usb_file* file, const char* name, int command, void* argument,
                               unsigned int argument_bytes, void* buffer, unsigned int buffer_bytes);

static add_drv_function original_add_drv = NULL;
static const iop_device_t* volatile mass_device = NULL;
static uint32_t* ioman_table = NULL;
static volatile int is_installed = 0;

static connect_fs_function original_connect_fs = NULL;
static int (*original_connect_bd)(struct block_device* bd) = NULL;
static void (*original_disconnect_bd)(struct block_device* bd) = NULL;
static uint32_t* bdm_table = NULL;

// The block device of "mass0:". The file system driver gives the unit 0 to the first volume that it mounts while the
// unit has no volume.
static struct block_device* volatile unit_device = NULL;
static volatile int is_free_space_quick = 0;

static uint8_t boot_sector[MONITOR_SECTOR_BYTES] __attribute__((aligned(64)));
static uint8_t info_sector[MONITOR_SECTOR_BYTES] __attribute__((aligned(64)));

static int add_drv_hook(iop_device_t* const device)
{
    if (device != NULL && device->name != NULL && strcmp(device->name, MASS_NAME) == 0) mass_device = device;

    return original_add_drv(device);
}

// Sends a command to "mass0:". Returns a negative value if the unit has no volume or if the driver has no `devctl`.
static int call_unit(const int command, void* const buffer, const unsigned int buffer_bytes)
{
    const iop_device_t* const device = mass_device;
    if (device == NULL || device->ops == NULL || (device->type & DEVICE_TYPE_FSEXT) == 0) return -1;

    const devctl_function devctl = ((const devctl_function*)device->ops)[OPS_INDEX_DEVCTL];
    if (devctl == NULL) return -1;

    struct usb_file file = {0};
    file.device = device;

    return devctl(&file, MASS_NAME ":", command, NULL, 0, buffer, buffer_bytes);
}

// This command reads no sector.
static int is_unit_mounted(void)
{
    uint32_t sector_bytes = 0;
    return call_unit(USBMASS_DEVCTL_GET_SECTOR_SIZE, &sector_bytes, sizeof sector_bytes) >= 0;
}

static int inspect_volume(struct block_device* const bd)
{
    if (bd->sectorSize != MONITOR_SECTOR_BYTES) return 0;
    if (bd->read(bd, 0, boot_sector, 1) != 1 || bd->read(bd, 1, info_sector, 1) != 1) return 0;

    return monitor_is_free_space_quick(boot_sector, info_sector);
}

// The unit 0 can lose its volume while the driver mounts this one. If this volume then has the unit 0, its free space
// stays unknown, because nothing read its sectors before the mount. Only the thread of this function mounts volumes.
static int connect_other_volume(struct block_device* const bd)
{
    const int result = original_connect_bd(bd);
    if (result == 0 && unit_device == NULL && is_unit_mounted()) unit_device = bd;

    return result;
}

// The volume is read here because no other thread uses the block device before the mount. The block device has no lock.
static int connect_bd_hook(struct block_device* const bd)
{
    if (unit_device != NULL) return connect_other_volume(bd);

    is_free_space_quick = inspect_volume(bd);

    const int result = original_connect_bd(bd);
    if (result != 0)
    {
        is_free_space_quick = 0;
        return result;
    }

    unit_device = bd;
    if (!is_free_space_quick) printf("launcher_monitor: the USB volume has no quick free space\n");

    return result;
}

static void disconnect_bd_hook(struct block_device* const bd)
{
    // The driver can wait for its lock, and a volume that mounts after that gets the unit 0.
    if (bd == unit_device)
    {
        is_free_space_quick = 0;
        unit_device = NULL;
    }

    original_disconnect_bd(bd);
}

static void connect_fs_hook(struct file_system* const fs)
{
    if (original_connect_bd == NULL && strcmp(fs->name, FAT_NAME) == 0)
    {
        original_connect_bd = fs->connect_bd;
        original_disconnect_bd = fs->disconnect_bd;
        fs->connect_bd = connect_bd_hook;
        fs->disconnect_bd = disconnect_bd_hook;
    }

    original_connect_fs(fs);
}

static int install_volume_check(void)
{
    uint16_t version = 0;
    uint32_t* const table = (uint32_t*)monitor_find_library("bdm", MONITOR_BDM_VERSION, &version);
    if (table == NULL || version != MONITOR_BDM_VERSION) return 0;

    original_connect_fs = (connect_fs_function)table[MONITOR_BDM_ORDINAL_CONNECT_FS];
    table[MONITOR_BDM_ORDINAL_CONNECT_FS] = (uint32_t)connect_fs_hook;
    bdm_table = table;
    return 1;
}

int usb_space_install(void)
{
    uint16_t version = 0;
    uint32_t* const table = (uint32_t*)monitor_find_library("ioman", MONITOR_IOMAN_VERSION, &version);
    if (table == NULL || !monitor_check_ioman_exports(version, table)) return 0;
    if (!install_volume_check()) return 0;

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
    bdm_table[MONITOR_BDM_ORDINAL_CONNECT_FS] = (uint32_t)original_connect_fs;
    is_installed = 0;
    mass_device = NULL;
}

int usb_space_is_registered(void)
{
    return !is_installed || mass_device != NULL;
}

uint32_t usb_space_read(void)
{
    if (!is_free_space_quick) return MONITOR_FREE_UNKNOWN;

    uint64_t bytes = 0;
    const int result = call_unit(USBMASS_DEVCTL_GET_FREE_SIZE, &bytes, sizeof bytes);

    return monitor_kib_of_bytes(result, bytes);
}
