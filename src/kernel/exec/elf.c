
#include <stdint.h>
#include <stddef.h>

#include "exec/elf.h"

int elf_validate(const Elf64_Ehdr *header, size_t file_size)
{
    if (!header || file_size < sizeof(Elf64_Ehdr))
        return 0;

    if (header->e_ident[0] != ELF_MAGIC_0 ||
        header->e_ident[1] != ELF_MAGIC_1 ||
        header->e_ident[2] != ELF_MAGIC_2 ||
        header->e_ident[3] != ELF_MAGIC_3)
        return 0;

    if (header->e_ident[4] != ELFCLASS64)
        return 0;

    if (header->e_ident[5] != ELFDATA2LSB)
        return 0;

    if (header->e_ident[6] != EV_CURRENT)
        return 0;

    if (header->e_machine != EM_X86_64)
        return 0;

    if (header->e_version != EV_CURRENT)
        return 0;

    if (header->e_type != ET_EXEC &&
        header->e_type != ET_DYN)
        return 0;

    if (header->e_ehsize != sizeof(Elf64_Ehdr))
        return 0;

    if (header->e_phentsize != sizeof(Elf64_Phdr))
        return 0;

    if (header->e_phoff > (uint64_t)file_size)
        return 0;

    if (header->e_phnum >
        (file_size - (size_t)header->e_phoff) /
        sizeof(Elf64_Phdr))
        return 0;

    return 1;
}

int elf_validate_phdr(
    const Elf64_Phdr *phdr,
    size_t file_size
)
{
    if (!phdr)
        return 0;

    if (phdr->p_type != PT_LOAD && phdr->p_type != PT_TLS)
        return 1;

    if (phdr->p_type == PT_TLS &&
        (phdr->p_filesz > phdr->p_memsz ||
         phdr->p_offset > (uint64_t)file_size ||
         phdr->p_filesz > file_size - (size_t)phdr->p_offset ||
         (uint64_t)(size_t)phdr->p_offset != phdr->p_offset ||
         (uint64_t)(size_t)phdr->p_filesz != phdr->p_filesz ||
         (uint64_t)(size_t)phdr->p_memsz != phdr->p_memsz ||
         phdr->p_vaddr > UINT64_MAX - phdr->p_memsz))
        return 0;

    if ((phdr->p_flags & ~(PF_R | PF_W | PF_X)) != 0)
        return 0;
    if (phdr->p_type == PT_LOAD &&
        (phdr->p_flags & (PF_W | PF_X)) == (PF_W | PF_X))
        return 0;

    if (phdr->p_type == PT_LOAD &&
        (phdr->p_filesz > phdr->p_memsz ||
         phdr->p_offset > (uint64_t)file_size ||
         phdr->p_filesz > file_size - (size_t)phdr->p_offset ||
         (uint64_t)(size_t)phdr->p_offset != phdr->p_offset ||
         (uint64_t)(size_t)phdr->p_filesz != phdr->p_filesz ||
         (uint64_t)(size_t)phdr->p_memsz != phdr->p_memsz ||
         phdr->p_vaddr > UINT64_MAX - phdr->p_memsz))
        return 0;

    if (phdr->p_align > 1) {
        if ((phdr->p_align & (phdr->p_align - 1)) != 0)
            return 0;

        if (phdr->p_vaddr % phdr->p_align !=
            phdr->p_offset % phdr->p_align)
            return 0;
    }

    return 1;
}
