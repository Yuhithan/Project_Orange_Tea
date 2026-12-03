
#pragma once

#include <stdint.h>

#define GDT_RING_0 0
#define GDT_RING_3 3

#define GDT_SELECTOR_CS_KERNEL 0x08
#define GDT_SELECTOR_DS_KERNEL 0x10

#define GDT_SELECTOR_DS_USER 0x1B
#define GDT_SELECTOR_CS_USER 0x23

#define GDT_SELECTOR_TSS 0x28


void gdt_init(void);
void gdt_set_kernel_stack(uint64_t stack_top);
