#ifndef KERNEL_EXEC_EXECUTE_H
#define KERNEL_EXEC_EXECUTE_H

#include <stdint.h>

int elf_exec_file(const char *path, int *exit_status);
uint64_t elf_exec_syscall_dispatch(
    uint64_t number,
    uint64_t argument0,
    uint64_t argument1,
    uint64_t argument2,
    uint64_t argument3,
    uint64_t argument4,
    uint64_t argument5
);
uint64_t elf_exec_diet_syscall_dispatch(
    uint64_t number,
    uint64_t argument0,
    uint64_t argument1,
    uint64_t argument2,
    uint64_t argument3,
    uint64_t argument4,
    uint64_t argument5
);
void elf_exec_user_fault(uint64_t vector) __attribute__((noreturn));

#endif
