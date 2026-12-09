#pragma once

#include <stdbool.h>
#include <stdint.h>

bool boot_screen_init(void);
void boot_screen_update(uint8_t progress, const char *status);
void boot_screen_wait_one_second(void);
void boot_screen_tick(void);