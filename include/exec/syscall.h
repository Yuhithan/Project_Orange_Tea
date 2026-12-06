#ifndef ORTOS_EXEC_SYSCALL_H
#define ORTOS_EXEC_SYSCALL_H

#include <stddef.h>
#include <stdint.h>

enum {
    ORTOS_SYSCALL_EXIT = 1,
    ORTOS_SYSCALL_WRITE = 2,
    ORTOS_SYSCALL_READ = 0x1000,
    ORTOS_SYSCALL_OPENAT = 0x1001,
    ORTOS_SYSCALL_CLOSE = 0x1002,
    ORTOS_SYSCALL_MMAP = 0x1003,
    ORTOS_SYSCALL_MUNMAP = 0x1004,
    ORTOS_SYSCALL_BRK = 0x1005,
    ORTOS_SYSCALL_GETPID = 0x1006,
    ORTOS_SYSCALL_CLOCK_GETTIME = 0x1007,
    ORTOS_SYSCALL_POLL = 0x1008,
    ORTOS_SYSCALL_SET_FS = 0x1009,
    ORTOS_SYSCALL_EXIT_GROUP = 0x100A,
    ORTOS_SYSCALL_SET_TID_ADDRESS = 0x100B,
    ORTOS_SYSCALL_READV = 0x100C,
    ORTOS_SYSCALL_WRITEV = 0x100D
};

static inline int64_t ortos_syscall3(
    uint64_t number,
    uint64_t argument0,
    uint64_t argument1,
    uint64_t argument2
)
{
    __asm__ volatile (
        "int $0x80"
        : "+a"(number)
        : "D"(argument0), "S"(argument1), "d"(argument2)
        : "rcx", "r11", "memory", "cc"
    );
    return (int64_t)number;
}

static inline int64_t ortos_syscall6(
    uint64_t number,
    uint64_t argument0,
    uint64_t argument1,
    uint64_t argument2,
    uint64_t argument3,
    uint64_t argument4,
    uint64_t argument5
)
{
    register uint64_t arg3 __asm__("r10") = argument3;
    register uint64_t arg4 __asm__("r8") = argument4;
    register uint64_t arg5 __asm__("r9") = argument5;
    __asm__ volatile (
        "int $0x80"
        : "+a"(number)
        : "D"(argument0), "S"(argument1), "d"(argument2),
          "r"(arg3), "r"(arg4), "r"(arg5)
        : "rcx", "r11", "memory", "cc"
    );
    return (int64_t)number;
}

static inline int64_t ortos_write(
    int file_descriptor,
    const void *buffer,
    size_t length
)
{
    return ortos_syscall3(
        ORTOS_SYSCALL_WRITE,
        (uint64_t)file_descriptor,
        (uint64_t)(uintptr_t)buffer,
        (uint64_t)length
    );
}

static inline __attribute__((noreturn)) void ortos_exit(int status)
{
    (void)ortos_syscall3(
        ORTOS_SYSCALL_EXIT,
        (uint64_t)status,
        0,
        0
    );
    __builtin_unreachable();
}

#endif
