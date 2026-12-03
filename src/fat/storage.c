#include "fat/storage.h"

#include "fat/fat.h"
#include "drivers/printf.h"

static DISK primary_disk;
static bool storage_ready;

bool storage_init(void)
{
    storage_ready = false;

    if (!Disk_Init(&primary_disk)) {
        printf_("Storage: primary-master ATA disk probe failed\n");
        return false;
    }
    if (!FAT_Init(&primary_disk)) {
        return false;
    }

    storage_ready = true;
    return true;
}

DISK *storage_get_disk(void)
{
    return storage_ready ? &primary_disk : 0;
}
