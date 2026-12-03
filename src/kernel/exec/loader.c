
#include <stdint.h>
#include <stddef.h>

#include "exec/elf.h"

static void read_phdr(
    Elf64_Phdr *phdr,
    const uint8_t *bytes,
    size_t offset
)
{
    uint8_t *destination = (uint8_t *)phdr;

    for (size_t i = 0; i < sizeof(*phdr); i++)
        destination[i] = bytes[offset + i];
}

static void read_ehdr(Elf64_Ehdr *header, const uint8_t *bytes)
{
    uint8_t *destination = (uint8_t *)header;

    for (size_t i = 0; i < sizeof(*header); i++)
        destination[i] = bytes[i];
}

static int relocated_address(
    uint64_t address,
    uint64_t load_bias,
    uint64_t *result
)
{
    if (address > UINT64_MAX - load_bias)
        return 0;

    *result = address + load_bias;
    return 1;
}

/*
 * The ops callbacks must operate in a fresh, isolated address space and
 * create user-accessible mappings. Dynamic linking and interpreters are not
 * supported; ET_DYN images must be static and use the supplied load bias.
 * PT_TLS is accepted when its initialization image is also covered by a
 * loadable segment. The caller must discard the address space if loading fails.
 */
int elf_load(
    const void *file,
    size_t file_size,
    const ElfLoadOps *ops,
    ElfLoadResult *result
)
{
    if (!file || !ops || !result ||
        !ops->map_segment || !ops->copy_to || !ops->zero)
        return -1;

    const uint8_t *bytes = (const uint8_t *)file;
    Elf64_Ehdr header_storage;
    read_ehdr(&header_storage, bytes);
    const Elf64_Ehdr *header = &header_storage;

    if (!elf_validate(header, file_size))
        return -2;

    if (header->e_type == ET_EXEC && ops->load_bias != 0)
        return -3;

    int has_load_segment = 0;
    int entry_is_executable = 0;
    int has_tls_segment = 0;
    int has_program_header_address = 0;
    uint64_t relocated_entry;
    uint64_t program_headers = 0;
    uint64_t image_end = 0;
    uint64_t tls_address = 0;
    Elf64_Phdr tls_segment = {0};
    size_t program_header_bytes =
        (size_t)header->e_phnum * sizeof(Elf64_Phdr);

    if (!relocated_address(header->e_entry, ops->load_bias, &relocated_entry))
        return -3;

    /* Validate the full image before creating any mappings. */
    for (uint16_t i = 0; i < header->e_phnum; i++) {
        Elf64_Phdr phdr;
        size_t offset = (size_t)header->e_phoff +
                        (size_t)i * sizeof(Elf64_Phdr);
        read_phdr(&phdr, bytes, offset);

        if (!elf_validate_phdr(&phdr, file_size))
            return -4;

        if (phdr.p_type == PT_DYNAMIC || phdr.p_type == PT_INTERP)
            return -5;

        if (phdr.p_type == PT_PHDR) {
            if (phdr.p_offset != header->e_phoff ||
                phdr.p_filesz < program_header_bytes ||
                phdr.p_memsz < program_header_bytes ||
                phdr.p_vaddr > UINT64_MAX - phdr.p_memsz ||
                !relocated_address(
                    phdr.p_vaddr,
                    ops->load_bias,
                    &program_headers))
                return -5;
            has_program_header_address = 1;
            continue;
        }

        if (phdr.p_type == PT_TLS) {
            if (has_tls_segment)
                return -5;
            tls_segment = phdr;
            has_tls_segment = 1;
            continue;
        }

        if (phdr.p_type != PT_LOAD || phdr.p_memsz == 0)
            continue;

        uint64_t start;
        uint64_t end;

        if (!relocated_address(phdr.p_vaddr, ops->load_bias, &start) ||
            phdr.p_memsz > UINT64_MAX - start)
            return -6;

        end = start + phdr.p_memsz;
        if (phdr.p_align > 1 &&
            ops->load_bias % phdr.p_align != 0)
            return -6;

        if (end > image_end)
            image_end = end;
        if (!has_program_header_address &&
            phdr.p_offset <= header->e_phoff &&
            header->e_phoff - phdr.p_offset <= phdr.p_filesz &&
            program_header_bytes <=
                phdr.p_filesz - (header->e_phoff - phdr.p_offset)) {
            uint64_t phdr_vaddr =
                phdr.p_vaddr + (header->e_phoff - phdr.p_offset);
            if (!relocated_address(
                    phdr_vaddr,
                    ops->load_bias,
                    &program_headers))
                return -6;
            has_program_header_address = 1;
        }

        has_load_segment = 1;
        if ((phdr.p_flags & PF_X) != 0 &&
            relocated_entry >= start && relocated_entry < end)
            entry_is_executable = 1;
    }

    if (!has_load_segment || !entry_is_executable)
        return -7;

    if (!has_program_header_address)
        return -7;

    int program_headers_are_loaded = 0;
    for (uint16_t i = 0; i < header->e_phnum; i++) {
        Elf64_Phdr phdr;
        size_t offset = (size_t)header->e_phoff +
                        (size_t)i * sizeof(Elf64_Phdr);
        read_phdr(&phdr, bytes, offset);
        if (phdr.p_type != PT_LOAD ||
            header->e_phoff < phdr.p_offset ||
            header->e_phoff - phdr.p_offset > phdr.p_filesz ||
            program_header_bytes >
                phdr.p_filesz - (header->e_phoff - phdr.p_offset))
            continue;
        program_headers_are_loaded = 1;
        break;
    }
    if (!program_headers_are_loaded)
        return -7;

    if (has_tls_segment) {
        int tls_is_covered = 0;
        if (!relocated_address(
                tls_segment.p_vaddr,
                ops->load_bias,
                &tls_address))
            return -7;

        for (uint16_t i = 0; i < header->e_phnum; i++) {
            Elf64_Phdr phdr;
            size_t offset = (size_t)header->e_phoff +
                            (size_t)i * sizeof(Elf64_Phdr);
            read_phdr(&phdr, bytes, offset);
            if (phdr.p_type != PT_LOAD ||
                tls_segment.p_offset < phdr.p_offset ||
                tls_segment.p_offset > phdr.p_offset + phdr.p_filesz ||
                tls_segment.p_filesz >
                    phdr.p_offset + phdr.p_filesz - tls_segment.p_offset ||
                tls_segment.p_vaddr < phdr.p_vaddr ||
                tls_segment.p_vaddr > phdr.p_vaddr + phdr.p_memsz ||
                tls_segment.p_memsz >
                    phdr.p_vaddr + phdr.p_memsz - tls_segment.p_vaddr)
                continue;
            tls_is_covered = 1;
            break;
        }
        if (!tls_is_covered)
            return -7;
    }

    for (uint16_t i = 0; i < header->e_phnum; i++) {
        Elf64_Phdr phdr;
        size_t offset = (size_t)header->e_phoff +
                        (size_t)i * sizeof(Elf64_Phdr);
        read_phdr(&phdr, bytes, offset);

        if (phdr.p_type != PT_LOAD || phdr.p_memsz == 0)
            continue;

        uint64_t start;
        if (!relocated_address(phdr.p_vaddr, ops->load_bias, &start))
            return -8;

        if (!ops->map_segment(
                ops->context,
                start,
                (size_t)phdr.p_memsz,
                phdr.p_flags))
            return -9;

        if (phdr.p_filesz != 0 &&
            !ops->copy_to(
                ops->context,
                start,
                bytes + (size_t)phdr.p_offset,
                (size_t)phdr.p_filesz))
            return -10;

        size_t bss_size = (size_t)(phdr.p_memsz - phdr.p_filesz);
        uint64_t bss_start = start + phdr.p_filesz;
        if (bss_size != 0 &&
            !ops->zero(ops->context, bss_start, bss_size))
            return -11;
    }

    *result = (ElfLoadResult) {
        .entry_point = relocated_entry,
        .load_bias = ops->load_bias,
        .program_headers = program_headers,
        .program_header_size = sizeof(Elf64_Phdr),
        .program_header_count = header->e_phnum,
        .image_end = image_end,
        .tls_address = has_tls_segment
            ? tls_address
            : 0,
        .tls_file_size = has_tls_segment ? tls_segment.p_filesz : 0,
        .tls_memory_size = has_tls_segment ? tls_segment.p_memsz : 0,
        .tls_alignment = has_tls_segment ? tls_segment.p_align : 0
    };
    return 0;
}
