#include <kernel.h>
#include <loadfile.h>
#include <sifrpc.h>
#include <stdio.h>
#include <fcntl.h>
#include <unistd.h>

static const char TABLE[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
static unsigned char buffer[256 * 1024];

static void dump_file(const char* path)
{
    int fd = open(path, O_RDONLY);
    if (fd < 0)
    {
        printf("DUMP %s open %d\n", path, fd);
        return;
    }

    int size = 0;
    int got;
    while (size < (int)sizeof(buffer) && (got = read(fd, buffer + size, sizeof(buffer) - size)) > 0) size += got;
    close(fd);

    printf("DUMP %s size %d\n", path, size);

    char line[97];
    int used = 0;
    for (int i = 0; i < size; i += 3)
    {
        unsigned value = buffer[i] << 16;
        if (i + 1 < size) value |= buffer[i + 1] << 8;
        if (i + 2 < size) value |= buffer[i + 2];

        line[used++] = TABLE[(value >> 18) & 63];
        line[used++] = TABLE[(value >> 12) & 63];
        line[used++] = i + 1 < size ? TABLE[(value >> 6) & 63] : '=';
        line[used++] = i + 2 < size ? TABLE[value & 63] : '=';

        if (used == 96 || i + 3 >= size)
        {
            line[used] = '\0';
            printf("B64 %s\n", line);
            used = 0;
        }
    }

    printf("DUMP %s end\n", path);
}

int main(void)
{
    SifInitRpc(0);
    SifLoadFileInit();
    printf("load sio2man %d\n", SifLoadModule("rom0:SIO2MAN", 0, NULL));
    printf("load mcman %d\n", SifLoadModule("rom0:MCMAN", 0, NULL));

    dump_file("mc0:/PS1_DKWDRV/icon.sys");
    dump_file("mc0:/PS1_DKWDRV/list.icn");
    dump_file("mc0:/BOOT/icon.sys");
    dump_file("mc0:/BOOT/BOOT.icn");

    printf("[ps2rig] exit=0\n");
    SleepThread();
    return 0;
}
