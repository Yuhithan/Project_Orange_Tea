#pragma once

#include <stdbool.h>
#include <stdint.h>

bool boot_screen_init(void);
void boot_screen_update(uint8_t progress, const char *status);
