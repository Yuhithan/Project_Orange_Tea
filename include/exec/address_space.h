#ifndef KERNEL_EXEC_ADDRESS_SPACE_H
#define KERNEL_EXEC_ADDRESS_SPACE_H

#include <stddef.h>
#include <stdint.h>

#include "exec/elf.h"

#define EXEC_USER_MIN UINT64_C(0x00400000)
#define EXEC_USER_LIMIT UINT64_C(0xC0000000)
#define EXEC_USER_STACK_TOP UINT64_C(0xBFFFF000)
#define EXEC_USER_STACK_SIZE (8u * 4096u)
#define EXEC_USER_MMAP_MIN UINT64_C(0x10000000)
#define EXEC_USER_MMAP_LIMIT \
    (EXEC_USER_STACK_TOP - EXEC_USER_STACK_SIZE)

typedef struct {
    uint64_t *pml4;
    uint64_t *pdpt;
    uint64_t *page_directories[4];
    uint64_t heap_start;
    uint64_t heap_current;
} ElfAddressSpace;

int elf_address_space_create(ElfAddressSpace *space);
void elf_address_space_destroy(ElfAddressSpace *space);

int elf_address_space_map_segment(
    void *context,
    uint64_t virtual_address,
    size_t size,
    uint32_t flags
);

int elf_address_space_mmap(
    ElfAddressSpace *space,
    uint64_t address,
    size_t size,
    uint32_t flags,
    int fixed,
    uint64_t *mapped_address
);

int elf_address_space_munmap(
    ElfAddressSpace *space,
    uint64_t address,
    size_t size
);

int elf_address_space_set_brk(
    ElfAddressSpace *space,
    uint64_t initial_break
);

int elf_address_space_brk(
    ElfAddressSpace *space,
    uint64_t requested_break,
    uint64_t *current_break
);

int elf_address_space_copy_to(
    void *context,
    uint64_t virtual_address,
    const void *source,
    size_t size
);

int elf_address_space_zero(
    void *context,
    uint64_t virtual_address,
    size_t size
);

int elf_address_space_copy_from_user(
    const ElfAddressSpace *space,
    void *destination,
    uint64_t user_address,
    size_t size
);

uint64_t elf_address_space_root(const ElfAddressSpace *space);

#endif
