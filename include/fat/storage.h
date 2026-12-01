#pragma once

#include <stdbool.h>

#include "fat/disk.h"

bool storage_init(void);
DISK *storage_get_disk(void);
