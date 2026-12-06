#include <stddef.h>
#include <stdint.h>

#include "x86_64/gdt.h"


#define GDT_ENTRY_COUNT 7
#define KERNEL_STACK_SIZE 16384
#define GDT_TSS_INDEX (GDT_SELECTOR_TSS / 8)

typedef struct __attribute__((packed)) {
    uint16_t limit;
    uint64_t base;
} GdtPointer;

typedef struct __attribute__((packed)) {
    uint32_t reserved0;
    uint64_t rsp0;
    uint64_t rsp1;
    uint64_t rsp2;
    uint64_t reserved1;
    uint64_t ist1;
    uint64_t ist2;
    uint64_t ist3;
    uint64_t ist4;
    uint64_t ist5;
    uint64_t ist6;
    uint64_t ist7;
    uint64_t reserved2;
    uint16_t reserved3;
    uint16_t io_map_base;
} GdtTss;

static uint64_t gdt[GDT_ENTRY_COUNT];
static GdtTss tss;
static uint8_t kernel_stack[KERNEL_STACK_SIZE] __attribute__((aligned(16)));

static uint64_t tss_descriptor(uint64_t base, uint32_t limit)
{
    return (uint64_t)(limit & 0xFFFFu) |
           ((base & 0xFFFFFFu) << 16) |
           (UINT64_C(0x89) << 40) |
           ((uint64_t)((limit >> 16) & 0x0Fu) << 48) |
           (((base >> 24) & 0xFFu) << 56);
}

static void install_tss_descriptor(void)
{
    uint64_t base = (uint64_t)(uintptr_t)&tss;
    uint32_t limit = (uint32_t)(sizeof(tss) - 1);

    gdt[GDT_TSS_INDEX] = tss_descriptor(base, limit);
    gdt[GDT_TSS_INDEX + 1] = base >> 32;
}

void gdt_set_kernel_stack(uint64_t stack_top)
{
    tss.rsp0 = stack_top;
}

void gdt_init(void)
{
    gdt[0] = 0;
    gdt[1] = UINT64_C(0x00AF9A000000FFFF);
    gdt[2] = UINT64_C(0x00CF92000000FFFF);
    gdt[3] = UINT64_C(0x00CFF2000000FFFF);
    gdt[4] = UINT64_C(0x00AFFA000000FFFF);

    tss = (GdtTss){0};
    tss.rsp0 = (uint64_t)(uintptr_t)(kernel_stack + sizeof(kernel_stack));
    tss.io_map_base = sizeof(tss);
    install_tss_descriptor();

    GdtPointer pointer = {
        .limit = (uint16_t)(sizeof(gdt) - 1),
        .base = (uint64_t)(uintptr_t)gdt
    };

    __asm__ volatile (
        "lgdt %0\n"
        "pushq %[kernel_cs]\n"
        "leaq 1f(%%rip), %%rax\n"
        "pushq %%rax\n"
        "lretq\n"
        "1:\n"
        "movw %[kernel_ds], %%ax\n"
        "movw %%ax, %%ds\n"
        "movw %%ax, %%es\n"
        "movw %%ax, %%ss\n"
        "movw %[tss_selector], %%ax\n"
        "ltr %%ax\n"
        :
        : "m"(pointer),
          [kernel_cs] "i"(GDT_SELECTOR_CS_KERNEL),
          [kernel_ds] "i"(GDT_SELECTOR_DS_KERNEL),
          [tss_selector] "i"(GDT_SELECTOR_TSS)
        : "rax", "memory"
    );
}
