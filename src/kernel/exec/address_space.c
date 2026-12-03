#include <stddef.h>
#include <stdint.h>

#include "core/memory.h"
#include "exec/address_space.h"

#define PAGE_PRESENT UINT64_C(0x001)
#define PAGE_WRITABLE UINT64_C(0x002)
#define PAGE_USER UINT64_C(0x004)
#define PAGE_LARGE UINT64_C(0x080)
#define PAGE_ACCESSED UINT64_C(0x020)
#define PAGE_DIRTY UINT64_C(0x040)
#define PAGE_EXECUTABLE UINT64_C(0x200)
#define PAGE_NO_EXECUTE (UINT64_C(1) << 63)
#define PAGE_FRAME_MASK UINT64_C(0x000FFFFFFFFFF000)
#define LARGE_FRAME_MASK UINT64_C(0x000FFFFFFFE00000)
#define PAGE_OFFSET_MASK UINT64_C(0xFFF)
#define PAGE_INDEX_MASK UINT64_C(0x1FF)

extern uint8_t __kernel_start[];
extern uint8_t __kernel_end[];

static int nx_checked;
static int nx_enabled;

static void enable_nx_if_available(void)
{
    if (nx_checked)
        return;
    nx_checked = 1;

    uint32_t eax = UINT32_C(0x80000000);
    uint32_t ebx;
    uint32_t ecx;
    uint32_t edx;
    __asm__ volatile (
        "cpuid"
        : "+a"(eax), "=b"(ebx), "=c"(ecx), "=d"(edx)
    );
    if (eax < UINT32_C(0x80000001))
        return;

    eax = UINT32_C(0x80000001);
    __asm__ volatile (
        "cpuid"
        : "+a"(eax), "=b"(ebx), "=c"(ecx), "=d"(edx)
    );
    if ((edx & (UINT32_C(1) << 20)) == 0)
        return;

    uint32_t efer_low;
    uint32_t efer_high;
    ecx = UINT32_C(0xC0000080);
    __asm__ volatile (
        "rdmsr"
        : "=a"(efer_low), "=d"(efer_high)
        : "c"(ecx)
    );
    efer_low |= UINT32_C(1) << 11;
    __asm__ volatile (
        "wrmsr"
        :
        : "c"(ecx), "a"(efer_low), "d"(efer_high)
        : "memory"
    );
    nx_enabled = 1;
}

static void copy_page(uint64_t *destination, const uint64_t *source)
{
    for (size_t i = 0; i < OR_PAGE_SIZE / sizeof(uint64_t); i++)
        destination[i] = source[i];
}

static uint64_t replace_frame(uint64_t entry, uint64_t frame)
{
    return (entry & ~PAGE_FRAME_MASK) | (frame & PAGE_FRAME_MASK);
}

static int page_is_user_address(uint64_t address)
{
    if (address < EXEC_USER_MIN || address >= EXEC_USER_LIMIT)
        return 0;

    uint64_t page_start = address & ~PAGE_OFFSET_MASK;
    uint64_t page_end = page_start + OR_PAGE_SIZE;
    uint64_t kernel_start = (uint64_t)(uintptr_t)__kernel_start;
    uint64_t kernel_end = (uint64_t)(uintptr_t)__kernel_end;

    return page_end <= kernel_start || page_start >= kernel_end;
}

int elf_address_space_create(ElfAddressSpace *space)
{
    if (!space)
        return 0;

    enable_nx_if_available();
    *space = (ElfAddressSpace){0};

    uint64_t current_cr3;
    __asm__ volatile ("mov %%cr3, %0" : "=r"(current_cr3));

    const uint64_t *kernel_pml4 =
        (const uint64_t *)(uintptr_t)(current_cr3 & PAGE_FRAME_MASK);
    if ((kernel_pml4[0] & PAGE_PRESENT) == 0)
        return 0;

    const uint64_t *kernel_pdpt =
        (const uint64_t *)(uintptr_t)(kernel_pml4[0] & PAGE_FRAME_MASK);

    space->pml4 = page_alloc();
    space->pdpt = page_alloc();
    if (!space->pml4 || !space->pdpt)
        goto failed;

    copy_page(space->pml4, kernel_pml4);
    copy_page(space->pdpt, kernel_pdpt);

    for (size_t i = 0; i < 4; i++) {
        uint64_t directory_entry = kernel_pdpt[i];
        if ((directory_entry & PAGE_PRESENT) == 0)
            goto failed;

        const uint64_t *kernel_directory =
            (const uint64_t *)(uintptr_t)(directory_entry & PAGE_FRAME_MASK);
        space->page_directories[i] = page_alloc();
        if (!space->page_directories[i])
            goto failed;

        copy_page(space->page_directories[i], kernel_directory);
        space->pdpt[i] = replace_frame(
            directory_entry,
            (uint64_t)(uintptr_t)space->page_directories[i]
        ) | PAGE_USER;
    }

    space->pml4[0] = replace_frame(
        kernel_pml4[0],
        (uint64_t)(uintptr_t)space->pdpt
    ) | PAGE_USER;
    return 1;

failed:
    elf_address_space_destroy(space);
    return 0;
}

void elf_address_space_destroy(ElfAddressSpace *space)
{
    if (!space)
        return;

    for (size_t i = 0; i < 4; i++) {
        uint64_t *directory = space->page_directories[i];
        if (!directory)
            continue;

        for (size_t j = 0; j < OR_PAGE_SIZE / sizeof(uint64_t); j++) {
            uint64_t entry = directory[j];
            if ((entry & PAGE_PRESENT) == 0 || (entry & PAGE_LARGE) != 0)
                continue;

            uint64_t *page_table =
                (uint64_t *)(uintptr_t)(entry & PAGE_FRAME_MASK);
            for (size_t k = 0; k < OR_PAGE_SIZE / sizeof(uint64_t); k++) {
                uint64_t page_entry = page_table[k];
                if ((page_entry & (PAGE_PRESENT | PAGE_USER)) ==
                    (PAGE_PRESENT | PAGE_USER)) {
                    (void)page_free((void *)(uintptr_t)
                        (page_entry & PAGE_FRAME_MASK));
                }
            }
            (void)page_free(page_table);
        }

        (void)page_free(directory);
        space->page_directories[i] = 0;
    }

    if (space->pdpt)
        (void)page_free(space->pdpt);
    if (space->pml4)
        (void)page_free(space->pml4);

    *space = (ElfAddressSpace){0};
}

static uint64_t *page_table_for(
    ElfAddressSpace *space,
    uint64_t virtual_address,
    int split_large_page
)
{
    size_t pdpt_index = (size_t)((virtual_address >> 30) & 0x3u);
    size_t directory_index = (size_t)((virtual_address >> 21) & PAGE_INDEX_MASK);
    uint64_t *directory = space->page_directories[pdpt_index];
    if (!directory)
        return 0;

    uint64_t *directory_entry = &directory[directory_index];
    if ((*directory_entry & PAGE_PRESENT) == 0)
        return 0;

    if ((*directory_entry & PAGE_LARGE) != 0) {
        if (!split_large_page)
            return 0;

        uint64_t *page_table = page_alloc();
        if (!page_table)
            return 0;

        uint64_t frame = *directory_entry & LARGE_FRAME_MASK;
        for (size_t i = 0; i < OR_PAGE_SIZE / sizeof(uint64_t); i++)
            page_table[i] = (frame + (i * OR_PAGE_SIZE)) |
                            PAGE_PRESENT | PAGE_WRITABLE;

        *directory_entry =
            ((uint64_t)(uintptr_t)page_table & PAGE_FRAME_MASK) |
            PAGE_PRESENT | PAGE_WRITABLE | PAGE_USER;
        return page_table;
    }

    return (uint64_t *)(uintptr_t)(*directory_entry & PAGE_FRAME_MASK);
}

static int map_user_page(
    ElfAddressSpace *space,
    uint64_t virtual_address,
    uint32_t flags
)
{
    uint64_t *page_table = page_table_for(space, virtual_address, 1);
    if (!page_table)
        return 0;

    size_t page_index = (size_t)((virtual_address >> 12) & PAGE_INDEX_MASK);
    uint64_t *entry = &page_table[page_index];
    if ((*entry & (PAGE_PRESENT | PAGE_USER)) ==
        (PAGE_PRESENT | PAGE_USER)) {
        uint32_t combined_flags = flags;
        if ((*entry & PAGE_WRITABLE) != 0)
            combined_flags |= PF_W;
        if ((*entry & PAGE_EXECUTABLE) != 0)
            combined_flags |= PF_X;
        if ((combined_flags & (PF_W | PF_X)) == (PF_W | PF_X))
            return 0;

        *entry &= ~(PAGE_WRITABLE | PAGE_EXECUTABLE | PAGE_NO_EXECUTE);
        if ((combined_flags & PF_W) != 0)
            *entry |= PAGE_WRITABLE;
        if ((combined_flags & PF_X) != 0)
            *entry |= PAGE_EXECUTABLE;
        else if (nx_enabled)
            *entry |= PAGE_NO_EXECUTE;
        return 1;
    }

    if ((flags & (PF_W | PF_X)) == (PF_W | PF_X))
        return 0;

    void *page = page_alloc();
    if (!page)
        return 0;

    *entry = ((uint64_t)(uintptr_t)page & PAGE_FRAME_MASK) |
             PAGE_PRESENT | PAGE_USER;
    if ((flags & PF_W) != 0)
        *entry |= PAGE_WRITABLE;
    if ((flags & PF_X) != 0)
        *entry |= PAGE_EXECUTABLE;
    else if (nx_enabled)
        *entry |= PAGE_NO_EXECUTE;

    return 1;
}

int elf_address_space_map_segment(
    void *context,
    uint64_t virtual_address,
    size_t size,
    uint32_t flags
)
{
    ElfAddressSpace *space = context;
    if (!space || !space->pml4 || !space->pdpt)
        return 0;
    if (size == 0)
        return 1;
    if ((flags & ~(PF_R | PF_W | PF_X)) != 0 ||
        (flags & (PF_W | PF_X)) == (PF_W | PF_X) ||
        virtual_address > UINT64_MAX - size)
        return 0;

    uint64_t end = virtual_address + size;
    if (end > UINT64_MAX - PAGE_OFFSET_MASK)
        return 0;

    uint64_t first_page = virtual_address & ~PAGE_OFFSET_MASK;
    uint64_t end_page = (end + PAGE_OFFSET_MASK) & ~PAGE_OFFSET_MASK;
    if (first_page < EXEC_USER_MIN || end_page > EXEC_USER_LIMIT)
        return 0;

    for (uint64_t page = first_page; page < end_page; page += OR_PAGE_SIZE) {
        if (!page_is_user_address(page))
            return 0;
    }

    for (uint64_t page = first_page; page < end_page; page += OR_PAGE_SIZE) {
        if (!map_user_page(space, page, flags))
            return 0;
    }

    return 1;
}

static uint64_t *user_page_entry(
    ElfAddressSpace *space,
    uint64_t virtual_address
)
{
    if (!space || !page_is_user_address(virtual_address))
        return 0;

    uint64_t *page_table = page_table_for(space, virtual_address, 0);
    if (!page_table)
        return 0;

    size_t page_index = (size_t)((virtual_address >> 12) & PAGE_INDEX_MASK);
    uint64_t *entry = &page_table[page_index];
    if ((*entry & (PAGE_PRESENT | PAGE_USER)) !=
        (PAGE_PRESENT | PAGE_USER))
        return 0;

    return entry;
}

static int aligned_mapping_size(size_t size, uint64_t *result)
{
    if (size == 0 || size > SIZE_MAX - PAGE_OFFSET_MASK)
        return 0;

    *result = ((uint64_t)size + PAGE_OFFSET_MASK) & ~PAGE_OFFSET_MASK;
    return *result != 0;
}

static int user_range_is_free(
    ElfAddressSpace *space,
    uint64_t address,
    uint64_t length
)
{
    if (address > UINT64_MAX - length)
        return 0;
    uint64_t end = address + length;

    for (uint64_t page = address; page < end; page += OR_PAGE_SIZE) {
        if (!page_is_user_address(page) || user_page_entry(space, page))
            return 0;
    }
    return 1;
}

static void invalidate_user_page(uint64_t virtual_address)
{
    __asm__ volatile (
        "invlpg (%0)"
        :
        : "r"((uintptr_t)virtual_address)
        : "memory"
    );
}

static void collapse_identity_page_table(
    ElfAddressSpace *space,
    uint64_t virtual_address
)
{
    size_t pdpt_index = (size_t)((virtual_address >> 30) & 0x3u);
    size_t directory_index = (size_t)((virtual_address >> 21) & PAGE_INDEX_MASK);
    uint64_t *directory = space->page_directories[pdpt_index];
    if (!directory)
        return;

    uint64_t *directory_entry = &directory[directory_index];
    uint64_t entry = *directory_entry;
    if ((entry & PAGE_PRESENT) == 0 || (entry & PAGE_LARGE) != 0)
        return;

    uint64_t *page_table =
        (uint64_t *)(uintptr_t)(entry & PAGE_FRAME_MASK);
    uint64_t base = virtual_address & ~UINT64_C(0x1FFFFF);
    const uint64_t identity_flags = PAGE_PRESENT | PAGE_WRITABLE;
    const uint64_t compare_mask =
        PAGE_FRAME_MASK | PAGE_PRESENT | PAGE_WRITABLE | PAGE_USER |
        PAGE_NO_EXECUTE | PAGE_EXECUTABLE;
    for (size_t i = 0; i < OR_PAGE_SIZE / sizeof(uint64_t); i++) {
        uint64_t expected =
            (base + (i * OR_PAGE_SIZE)) | identity_flags;
        if ((page_table[i] & compare_mask) != expected)
            return;
    }

    *directory_entry = (base & LARGE_FRAME_MASK) |
                       PAGE_PRESENT | PAGE_WRITABLE | PAGE_LARGE;
    (void)page_free(page_table);
}

static int unmap_user_page(
    ElfAddressSpace *space,
    uint64_t virtual_address
)
{
    uint64_t *entry = user_page_entry(space, virtual_address);
    if (!entry)
        return 0;

    uint64_t frame = *entry & PAGE_FRAME_MASK;
    if (!memory_range_valid((const void *)(uintptr_t)frame, OR_PAGE_SIZE) ||
        page_free((void *)(uintptr_t)frame) != 0)
        return 0;

    *entry = (virtual_address & PAGE_FRAME_MASK) |
             PAGE_PRESENT | PAGE_WRITABLE;

    invalidate_user_page(virtual_address);
    collapse_identity_page_table(space, virtual_address);
    return 1;
}

static int map_user_range(
    ElfAddressSpace *space,
    uint64_t address,
    uint64_t length,
    uint32_t flags
)
{
    uint64_t end = address + length;
    uint64_t mapped_end = address;
    for (uint64_t page = address; page < end; page += OR_PAGE_SIZE) {
        if (!map_user_page(space, page, flags))
            goto rollback;
        mapped_end = page + OR_PAGE_SIZE;
    }
    return 1;

rollback:
    for (uint64_t page = address; page < end; page += OR_PAGE_SIZE) {
        if (page < mapped_end) {
            if (!unmap_user_page(space, page))
                return 0;
        }
    }
    return 0;
}

int elf_address_space_mmap(
    ElfAddressSpace *space,
    uint64_t address,
    size_t size,
    uint32_t flags,
    int fixed,
    uint64_t *mapped_address
)
{
    if (!space || !space->pml4 || !mapped_address ||
        (fixed != 0 && fixed != 1) ||
        (flags & ~(PF_R | PF_W | PF_X)) != 0 ||
        (flags & (PF_W | PF_X)) == (PF_W | PF_X))
        return 0;

    uint64_t length;
    if (!aligned_mapping_size(size, &length) ||
        length > EXEC_USER_LIMIT - EXEC_USER_MIN)
        return 0;

    if (fixed) {
        if ((address & PAGE_OFFSET_MASK) != 0 ||
            address < EXEC_USER_MIN ||
            address > EXEC_USER_LIMIT - length ||
            !user_range_is_free(space, address, length))
            return 0;
        if (!map_user_range(space, address, length, flags))
            return 0;
        *mapped_address = address;
        return 1;
    }

    uint64_t start = address;
    if (start == 0 || start < EXEC_USER_MMAP_MIN ||
        start >= EXEC_USER_MMAP_LIMIT)
        start = EXEC_USER_MMAP_MIN;
    else
        start &= ~PAGE_OFFSET_MASK;

    for (size_t pass = 0; pass < 2; pass++) {
        uint64_t first = pass == 0 ? start : EXEC_USER_MMAP_MIN;
        uint64_t limit = pass == 0 ? EXEC_USER_MMAP_LIMIT : start;
        if (length > limit - first)
            continue;

        uint64_t last = limit - length;
        for (uint64_t candidate = first;
             candidate <= last;
             candidate += OR_PAGE_SIZE) {
            if (!user_range_is_free(space, candidate, length))
                continue;
            if (!map_user_range(space, candidate, length, flags))
                return 0;
            *mapped_address = candidate;
            return 1;
        }
    }

    return 0;
}

int elf_address_space_munmap(
    ElfAddressSpace *space,
    uint64_t address,
    size_t size
)
{
    if (!space || !space->pml4 ||
        (address & PAGE_OFFSET_MASK) != 0)
        return 0;

    uint64_t length;
    if (!aligned_mapping_size(size, &length) ||
        length > EXEC_USER_LIMIT - EXEC_USER_MIN ||
        address < EXEC_USER_MIN ||
        address > EXEC_USER_LIMIT - length)
        return 0;

    uint64_t end = address + length;
    for (uint64_t page = address; page < end; page += OR_PAGE_SIZE) {
        uint64_t *entry = user_page_entry(space, page);
        if (!entry ||
            !memory_range_valid(
                (const void *)(uintptr_t)(*entry & PAGE_FRAME_MASK),
                OR_PAGE_SIZE))
            return 0;
    }

    for (uint64_t page = address; page < end; page += OR_PAGE_SIZE) {
        if (!unmap_user_page(space, page))
            return 0;
    }
    return 1;
}

int elf_address_space_set_brk(
    ElfAddressSpace *space,
    uint64_t initial_break
)
{
    if (!space || !space->pml4 ||
        initial_break < EXEC_USER_MIN ||
        initial_break >= EXEC_USER_MMAP_LIMIT)
        return 0;

    space->heap_start = initial_break;
    space->heap_current = initial_break;
    return 1;
}

int elf_address_space_brk(
    ElfAddressSpace *space,
    uint64_t requested_break,
    uint64_t *current_break
)
{
    if (!space || !space->pml4 || !current_break ||
        space->heap_start == 0)
        return 0;

    if (requested_break == 0) {
        *current_break = space->heap_current;
        return 1;
    }
    if (requested_break < space->heap_start ||
        requested_break >= EXEC_USER_MMAP_LIMIT) {
        *current_break = space->heap_current;
        return 0;
    }

    uint64_t old_page_end =
        (space->heap_current + PAGE_OFFSET_MASK) & ~PAGE_OFFSET_MASK;
    uint64_t new_page_end =
        (requested_break + PAGE_OFFSET_MASK) & ~PAGE_OFFSET_MASK;
    if (new_page_end > old_page_end) {
        uint64_t mapped_address;
        if (!elf_address_space_mmap(
                space,
                old_page_end,
                (size_t)(new_page_end - old_page_end),
                PF_R | PF_W,
                1,
                &mapped_address)) {
            *current_break = space->heap_current;
            return 0;
        }
    } else if (new_page_end < old_page_end) {
        if (!elf_address_space_munmap(
                space,
                new_page_end,
                (size_t)(old_page_end - new_page_end))) {
            *current_break = space->heap_current;
            return 0;
        }
    }

    space->heap_current = requested_break;
    *current_break = requested_break;
    return 1;
}

static int transfer_user_memory(
    ElfAddressSpace *space,
    uint64_t virtual_address,
    void *buffer,
    size_t size,
    int write_to_user,
    int clear
)
{
    if (size == 0)
        return 1;
    if (!buffer && !clear)
        return 0;
    if (virtual_address > UINT64_MAX - size)
        return 0;

    uint8_t *bytes = buffer;
    while (size != 0) {
        uint64_t *entry = user_page_entry(space, virtual_address);
        if (!entry)
            return 0;

        size_t page_offset = (size_t)(virtual_address & PAGE_OFFSET_MASK);
        size_t chunk = OR_PAGE_SIZE - page_offset;
        if (chunk > size)
            chunk = size;

        uint8_t *mapped = (uint8_t *)(uintptr_t)
            ((*entry & PAGE_FRAME_MASK) + page_offset);
        for (size_t i = 0; i < chunk; i++) {
            if (clear)
                mapped[i] = 0;
            else if (write_to_user)
                mapped[i] = bytes[i];
            else
                bytes[i] = mapped[i];
        }

        if (!clear)
            bytes += chunk;
        virtual_address += chunk;
        size -= chunk;
    }

    return 1;
}

int elf_address_space_copy_to(
    void *context,
    uint64_t virtual_address,
    const void *source,
    size_t size
)
{
    return transfer_user_memory(
        context,
        virtual_address,
        (void *)source,
        size,
        1,
        0
    );
}

int elf_address_space_zero(
    void *context,
    uint64_t virtual_address,
    size_t size
)
{
    return transfer_user_memory(
        context,
        virtual_address,
        0,
        size,
        1,
        1
    );
}

int elf_address_space_copy_from_user(
    const ElfAddressSpace *space,
    void *destination,
    uint64_t user_address,
    size_t size
)
{
    return transfer_user_memory(
        (ElfAddressSpace *)space,
        user_address,
        destination,
        size,
        0,
        0
    );
}

uint64_t elf_address_space_root(const ElfAddressSpace *space)
{
    return space ? (uint64_t)(uintptr_t)space->pml4 : 0;
}
