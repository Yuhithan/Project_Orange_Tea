
#ifndef KERNEL_ELF_H
#define KERNEL_ELF_H

#include <stddef.h>
#include <stdint.h>

/* ELF identification */
#define ELF_MAGIC_0 0x7F
#define ELF_MAGIC_1 'E'
#define ELF_MAGIC_2 'L'
#define ELF_MAGIC_3 'F'

#define ELFCLASS64 2
#define ELFDATA2LSB 1
#define EV_CURRENT 1

/* ELF file types */
#define ET_NONE 0
#define ET_REL  1
#define ET_EXEC 2
#define ET_DYN  3

/* Supported architecture */
#define EM_X86_64 62

/* Program header types */
#define PT_NULL 0
#define PT_LOAD 1
#define PT_DYNAMIC 2
#define PT_INTERP 3
#define PT_NOTE 4
#define PT_PHDR 6
#define PT_TLS 7

/* Segment permissions */
#define PF_X 1
#define PF_W 2
#define PF_R 4

/* ELF header */
typedef struct {
    unsigned char e_ident[16];

    uint16_t e_type;
    uint16_t e_machine;
    uint32_t e_version;

    uint64_t e_entry;
    uint64_t e_phoff;
    uint64_t e_shoff;

    uint32_t e_flags;

    uint16_t e_ehsize;
    uint16_t e_phentsize;
    uint16_t e_phnum;
    uint16_t e_shentsize;
    uint16_t e_shnum;
    uint16_t e_shstrndx;

} Elf64_Ehdr;

/* ELF program header */
typedef struct {
    uint32_t p_type;
    uint32_t p_flags;

    uint64_t p_offset;
    uint64_t p_vaddr;
    uint64_t p_paddr;

    uint64_t p_filesz;
    uint64_t p_memsz;

    uint64_t p_align;

} Elf64_Phdr;

typedef struct {
    uint64_t entry_point;
    uint64_t load_bias;
    uint64_t program_headers;
    uint16_t program_header_size;
    uint16_t program_header_count;
    uint64_t image_end;
    uint64_t tls_address;
    uint64_t tls_file_size;
    uint64_t tls_memory_size;
    uint64_t tls_alignment;
} ElfLoadResult;

/*
 * Callbacks return nonzero on success and map into a fresh user address
 * space. The caller must discard that address space if elf_load fails.
 */
typedef struct {
    void *context;
    uint64_t load_bias;
    int (*map_segment)(
        void *context,
        uint64_t virtual_address,
        size_t size,
        uint32_t flags
    );
    int (*copy_to)(
        void *context,
        uint64_t virtual_address,
        const void *source,
        size_t size
    );
    int (*zero)(
        void *context,
        uint64_t virtual_address,
        size_t size
    );
} ElfLoadOps;

int elf_validate(
    const Elf64_Ehdr *header,
    size_t file_size
);

int elf_validate_phdr(
    const Elf64_Phdr *phdr,
    size_t file_size
);

int elf_load(
    const void *file,
    size_t file_size,
    const ElfLoadOps *ops,
    ElfLoadResult *result
);

#endif
