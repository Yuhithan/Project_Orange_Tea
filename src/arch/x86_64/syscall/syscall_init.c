#include <stdint.h>

#include "syscall/diet/syscall.h"

#define IA32_EFER UINT32_C(0xC0000080)
#define IA32_STAR UINT32_C(0xC0000081)
#define IA32_LSTAR UINT32_C(0xC0000082)
#define IA32_FMASK UINT32_C(0xC0000084)

#define EFER_SYSCALL_ENABLE UINT64_C(0x1)
#define KERNEL_CODE_SELECTOR UINT64_C(0x08)
#define USER_SELECTOR_BASE UINT64_C(0x13)
#define SYSCALL_RFLAGS_MASK UINT64_C(0x47700)

extern void x86_64_syscall_entry(void);

static void write_msr(uint32_t msr, uint64_t value)
{
    __asm__ volatile (
        "wrmsr"
        :
        : "c"(msr),
          "a"((uint32_t)value),
          "d"((uint32_t)(value >> 32))
        : "memory"
    );
}

void diet_syscall_init(void)
{
    uint32_t low;
    uint32_t high;
    uint32_t msr = IA32_EFER;
    __asm__ volatile (
        "rdmsr"
        : "=a"(low), "=d"(high)
        : "c"(msr)
    );
    write_msr(msr, ((uint64_t)high << 32) |
                   (low | (uint32_t)EFER_SYSCALL_ENABLE));

    uint64_t star = (USER_SELECTOR_BASE << 48) |
                    (KERNEL_CODE_SELECTOR << 32);
    write_msr(IA32_STAR, star);
    write_msr(
        IA32_LSTAR,
        (uint64_t)(uintptr_t)x86_64_syscall_entry
    );
    write_msr(IA32_FMASK, SYSCALL_RFLAGS_MASK);
}