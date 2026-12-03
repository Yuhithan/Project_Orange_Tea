#include <stddef.h>
#include <stdint.h>

#include "core/memory.h"
#include "drivers/printf.h"
#include "exec/address_space.h"
#include "exec/elf.h"
#include "exec/execute.h"

#define TEST_PAGE_PRESENT UINT64_C(0x001)
#define TEST_PAGE_WRITABLE UINT64_C(0x002)
#define TEST_PAGE_USER UINT64_C(0x004)
#define TEST_PAGE_LARGE UINT64_C(0x080)
#define TEST_PAGE_FRAME_MASK UINT64_C(0x000FFFFFFFFFF000)
#define TEST_PAGE_INDEX_MASK UINT64_C(0x1FF)

static void debug_log(const char *text)
{
    while (*text) {
        char character = *text++;
        __asm__ volatile ("outb %0, $0xE9" : : "a"(character));
    }
}

static uint64_t *test_user_page_entry(
    ElfAddressSpace *space,
    uint64_t virtual_address
)
{
    size_t pdpt_index = (size_t)((virtual_address >> 30) & 0x3u);
    size_t directory_index = (size_t)((virtual_address >> 21) &
                                      TEST_PAGE_INDEX_MASK);
    size_t page_index = (size_t)((virtual_address >> 12) &
                                 TEST_PAGE_INDEX_MASK);
    uint64_t directory_entry =
        space->page_directories[pdpt_index][directory_index];
    if ((directory_entry & TEST_PAGE_PRESENT) == 0 ||
        (directory_entry & TEST_PAGE_LARGE) != 0)
        return 0;

    uint64_t *page_table =
        (uint64_t *)(uintptr_t)(directory_entry & TEST_PAGE_FRAME_MASK);
    return &page_table[page_index];
}

static int test_tls_elf_loading(void)
{
    uint8_t fixture[384] = {0};
    Elf64_Ehdr *header = (Elf64_Ehdr *)fixture;
    header->e_ident[0] = ELF_MAGIC_0;
    header->e_ident[1] = ELF_MAGIC_1;
    header->e_ident[2] = ELF_MAGIC_2;
    header->e_ident[3] = ELF_MAGIC_3;
    header->e_ident[4] = ELFCLASS64;
    header->e_ident[5] = ELFDATA2LSB;
    header->e_ident[6] = EV_CURRENT;
    header->e_type = ET_EXEC;
    header->e_machine = EM_X86_64;
    header->e_version = EV_CURRENT;
    header->e_entry = UINT64_C(0x400180);
    header->e_phoff = sizeof(Elf64_Ehdr);
    header->e_ehsize = sizeof(Elf64_Ehdr);
    header->e_phentsize = sizeof(Elf64_Phdr);
    header->e_phnum = 4;

    Elf64_Phdr *headers =
        (Elf64_Phdr *)(fixture + sizeof(Elf64_Ehdr));
    headers[0] = (Elf64_Phdr) {
        .p_type = PT_LOAD,
        .p_flags = PF_R | PF_X,
        .p_offset = 0,
        .p_vaddr = UINT64_C(0x400000),
        .p_filesz = 320,
        .p_memsz = OR_PAGE_SIZE,
        .p_align = OR_PAGE_SIZE
    };
    headers[1] = (Elf64_Phdr) {
        .p_type = PT_PHDR,
        .p_flags = PF_R,
        .p_offset = sizeof(Elf64_Ehdr),
        .p_vaddr = UINT64_C(0x400000) + sizeof(Elf64_Ehdr),
        .p_filesz = 4 * sizeof(Elf64_Phdr),
        .p_memsz = 4 * sizeof(Elf64_Phdr),
        .p_align = 8
    };
    headers[2] = (Elf64_Phdr) {
        .p_type = PT_LOAD,
        .p_flags = PF_R | PF_W,
        .p_offset = 320,
        .p_vaddr = UINT64_C(0x401140),
        .p_filesz = 4,
        .p_memsz = 16,
        .p_align = 8
    };
    headers[3] = (Elf64_Phdr) {
        .p_type = PT_TLS,
        .p_flags = PF_R | PF_W,
        .p_offset = 320,
        .p_vaddr = UINT64_C(0x401140),
        .p_filesz = 4,
        .p_memsz = 16,
        .p_align = 8
    };
    fixture[320] = 0x5A;
    fixture[321] = 0xA5;
    fixture[322] = 0x3C;
    fixture[323] = 0xC3;

    ElfAddressSpace space = {0};
    if (!elf_address_space_create(&space))
        return 0;

    ElfLoadOps ops = {
        .context = &space,
        .map_segment = elf_address_space_map_segment,
        .copy_to = elf_address_space_copy_to,
        .zero = elf_address_space_zero
    };
    ElfLoadResult result;
    int passed = elf_load(fixture, sizeof(fixture), &ops, &result) == 0 &&
        result.program_headers == UINT64_C(0x400040) &&
        result.program_header_size == sizeof(Elf64_Phdr) &&
        result.program_header_count == 4 &&
        result.image_end == UINT64_C(0x401150) &&
        result.tls_address == UINT64_C(0x401140) &&
        result.tls_file_size == 4 &&
        result.tls_memory_size == 16 &&
        result.tls_alignment == 8;

    uint8_t tls_contents[16] = {0};
    if (passed &&
        (!elf_address_space_copy_from_user(
             &space,
             tls_contents,
             result.tls_address,
             sizeof(tls_contents)) ||
         tls_contents[0] != 0x5A ||
         tls_contents[1] != 0xA5 ||
         tls_contents[2] != 0x3C ||
         tls_contents[3] != 0xC3))
        passed = 0;
    for (size_t i = 4; passed && i < sizeof(tls_contents); i++) {
        if (tls_contents[i] != 0)
            passed = 0;
    }

    elf_address_space_destroy(&space);
    return passed;
}

int memory_phase1_test(void)
{
    size_t initial_free_pages = page_free_count();
    void *page = page_alloc();
    if (!page || !memory_range_valid(page, OR_PAGE_SIZE))
        goto failed;
    if (page_free(page) != 0 ||
        page_free_count() != initial_free_pages)
        goto failed;

    void *allocation = kmalloc(9000);
    if (!allocation ||
        ((uintptr_t)allocation & 0xFu) != 0 ||
        !memory_range_valid(allocation, 9000))
        goto failed;
    kfree(allocation);
    if (page_free_count() != initial_free_pages)
        goto failed;

    ElfAddressSpace space = {0};
    if (!elf_address_space_create(&space))
        goto failed;
    size_t after_create_pages = page_free_count();
    uint64_t mapped = 0;
    if (!elf_address_space_mmap(
            &space,
            UINT64_C(0x20000000),
            3 * OR_PAGE_SIZE,
            PF_R | PF_W,
            1,
            &mapped) ||
        mapped != UINT64_C(0x20000000))
        goto failed_space;

    uint64_t *writable_entry = test_user_page_entry(&space, mapped);
    if (!writable_entry ||
        (*writable_entry & (TEST_PAGE_PRESENT | TEST_PAGE_USER |
                            TEST_PAGE_WRITABLE)) !=
            (TEST_PAGE_PRESENT | TEST_PAGE_USER | TEST_PAGE_WRITABLE))
        goto failed_space;

    static const char source[] = "cross-page mapping";
    char copy[sizeof(source)] = {0};
    if (!elf_address_space_copy_to(
            &space,
            mapped + OR_PAGE_SIZE - 4,
            source,
            sizeof(source)) ||
        !elf_address_space_copy_from_user(
            &space,
            copy,
            mapped + OR_PAGE_SIZE - 4,
            sizeof(source)))
        goto failed_space;
    for (size_t i = 0; i < sizeof(source); i++) {
        if (copy[i] != source[i])
            goto failed_space;
    }

    uint64_t overlap = 0;
    if (elf_address_space_mmap(
            &space,
            mapped,
            OR_PAGE_SIZE,
            PF_R,
            1,
            &overlap))
        goto failed_space;
    if (!elf_address_space_munmap(
            &space,
            mapped,
            3 * OR_PAGE_SIZE) ||
        page_free_count() != after_create_pages)
        goto failed_space;

    uint64_t readonly_mapping = 0;
    if (!elf_address_space_mmap(
            &space,
            UINT64_C(0x20000000),
            OR_PAGE_SIZE,
            PF_R,
            1,
            &readonly_mapping))
        goto failed_space;
    uint64_t *readonly_entry =
        test_user_page_entry(&space, readonly_mapping);
    if (!readonly_entry ||
        (*readonly_entry & (TEST_PAGE_PRESENT | TEST_PAGE_USER)) !=
            (TEST_PAGE_PRESENT | TEST_PAGE_USER) ||
        (*readonly_entry & TEST_PAGE_WRITABLE) != 0)
        goto failed_space;
    if (!elf_address_space_munmap(
            &space,
            readonly_mapping,
            OR_PAGE_SIZE) ||
        page_free_count() != after_create_pages)
        goto failed_space;

    uint64_t stack_base =
        EXEC_USER_STACK_TOP - EXEC_USER_STACK_SIZE;
    if (!elf_address_space_map_segment(
            &space,
            stack_base,
            EXEC_USER_STACK_SIZE,
            PF_R | PF_W) ||
        !elf_address_space_munmap(
            &space,
            stack_base,
            EXEC_USER_STACK_SIZE) ||
        page_free_count() != after_create_pages)
        goto failed_space;

    if (!elf_address_space_set_brk(&space, UINT64_C(0x30000023)))
        goto failed_space;
    uint64_t current_break = 0;
    if (!elf_address_space_brk(&space, 0, &current_break) ||
        current_break != UINT64_C(0x30000023))
        goto failed_space;
    uint64_t requested_break = UINT64_C(0x30002028);
    if (!elf_address_space_brk(&space, requested_break, &current_break) ||
        current_break != requested_break ||
        !elf_address_space_copy_to(
            &space,
            UINT64_C(0x30001000),
            source,
            sizeof(source)))
        goto failed_space;
    if (!elf_address_space_brk(
            &space,
            UINT64_C(0x30000023),
            &current_break) ||
        current_break != UINT64_C(0x30000023) ||
        page_free_count() != after_create_pages)
        goto failed_space;

    elf_address_space_destroy(&space);
    if (page_free_count() != initial_free_pages)
        goto failed;
    if (!test_tls_elf_loading())
        goto failed;

    debug_log("P1:PASS\n");
    printf_("Phase 1 memory tests passed.\n");
    return 1;

failed_space:
    elf_address_space_destroy(&space);
failed:
    debug_log("P1:FAIL\n");
    printf_("Phase 1 memory tests failed.\n");
    return 0;
}
