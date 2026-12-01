#include "fat/storage.h"

#include "fat/fat.h"

static DISK primary_disk;
static bool storage_ready;

bool storage_init(void)
{
    storage_ready = false;

    if (!Disk_Init(&primary_disk) || !FAT_Init(&primary_disk)) {
        return false;
    }

    storage_ready = true;
    return true;
}

DISK *storage_get_disk(void)
{
    return storage_ready ? &primary_disk : 0;
}
