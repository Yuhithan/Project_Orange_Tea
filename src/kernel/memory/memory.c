#include "core/memory.h"

#define OR_PHYSICAL_LIMIT (UINT64_C(1) << 32)
#define OR_PHYSICAL_PAGE_COUNT (OR_PHYSICAL_LIMIT / OR_PAGE_SIZE)
#define PAGE_UNAVAILABLE 0
#define PAGE_FREE 1
#define PAGE_ALLOCATED 2
#define PAGE_RESERVED 3
#define KMALLOC_HEADER_SIZE 16u
#define MULTIBOOT2_TAG_MEMORY_MAP 6u
#define MULTIBOOT2_TAG_MODULE 3u

struct Multiboot2Tag {
    uint32_t type;
    uint32_t size;
};

struct Multiboot2MemoryMapTag {
    struct Multiboot2Tag tag;
    uint32_t entry_size;
    uint32_t entry_version;
};

struct Multiboot2MemoryMapEntry {
    uint64_t address;
    uint64_t length;
    uint32_t type;
    uint32_t reserved;
};

static uint8_t page_state[OR_PHYSICAL_PAGE_COUNT];
static size_t free_pages;
static size_t next_page;
static int allocator_ready;

extern uint8_t __kernel_end[];

static uint32_t read_u32(const uint8_t *bytes)
{
    return (uint32_t)bytes[0] |
           ((uint32_t)bytes[1] << 8) |
           ((uint32_t)bytes[2] << 16) |
           ((uint32_t)bytes[3] << 24);
}

static uint64_t read_u64(const uint8_t *bytes)
{
    return (uint64_t)read_u32(bytes) |
           ((uint64_t)read_u32(bytes + 4) << 32);
}

static void mark_free_range(uint64_t start, uint64_t end)
{
    uint64_t kernel_end = (uint64_t)(uintptr_t)__kernel_end;
    if (start < kernel_end)
        start = kernel_end;
    if (start < UINT64_C(0x00100000))
        start = UINT64_C(0x00100000);
    if (end > OR_PHYSICAL_LIMIT)
        end = OR_PHYSICAL_LIMIT;
    if (start >= end || start > UINT64_MAX - (OR_PAGE_SIZE - 1u))
        return;

    uint64_t first = (start + OR_PAGE_SIZE - 1u) / OR_PAGE_SIZE;
    uint64_t last = end / OR_PAGE_SIZE;
    if (last > OR_PHYSICAL_PAGE_COUNT)
        last = OR_PHYSICAL_PAGE_COUNT;

    for (uint64_t page = first; page < last; page++) {
        if (page_state[page] == PAGE_UNAVAILABLE) {
            page_state[page] = PAGE_FREE;
            free_pages++;
        }
    }
}

static void mark_unavailable_range(uint64_t start, uint64_t end)
{
    if (end > OR_PHYSICAL_LIMIT)
        end = OR_PHYSICAL_LIMIT;
    if (start >= end || start >= OR_PHYSICAL_LIMIT)
        return;

    uint64_t first = start / OR_PAGE_SIZE;
    uint64_t last = (end + OR_PAGE_SIZE - 1u) / OR_PAGE_SIZE;
    if (last > OR_PHYSICAL_PAGE_COUNT)
        last = OR_PHYSICAL_PAGE_COUNT;

    for (uint64_t page = first; page < last; page++) {
        if (page_state[page] == PAGE_FREE) {
            page_state[page] = PAGE_UNAVAILABLE;
            free_pages--;
        }
    }
}

int memory_init(uint64_t multiboot_info_address)
{
    for (size_t i = 0; i < OR_PHYSICAL_PAGE_COUNT; i++)
        page_state[i] = PAGE_UNAVAILABLE;
    free_pages = 0;
    next_page = 0;
    allocator_ready = 0;

    if (multiboot_info_address >= OR_PHYSICAL_LIMIT - 8u)
        return 0;

    const uint8_t *info =
        (const uint8_t *)(uintptr_t)multiboot_info_address;
    uint32_t total_size = read_u32(info);
    if (total_size < 16u ||
        (uint64_t)total_size > OR_PHYSICAL_LIMIT - multiboot_info_address)
        return 0;

    int found_memory_map = 0;
    uint32_t offset = 8;
    while (offset <= total_size - sizeof(struct Multiboot2Tag)) {
        const uint8_t *tag_bytes = info + offset;
        uint32_t type = read_u32(tag_bytes);
        uint32_t size = read_u32(tag_bytes + 4);
        if (size < sizeof(struct Multiboot2Tag) ||
            size > total_size - offset)
            return 0;

        if (type == MULTIBOOT2_TAG_MEMORY_MAP) {
            if (size < sizeof(struct Multiboot2MemoryMapTag))
                return 0;

            uint32_t entry_size = read_u32(tag_bytes + 8);
            uint32_t entry_version = read_u32(tag_bytes + 12);
            if (entry_size < sizeof(struct Multiboot2MemoryMapEntry) ||
                entry_version != 0)
                return 0;

            uint32_t entries_size =
                size - (uint32_t)sizeof(struct Multiboot2MemoryMapTag);
            if (entries_size % entry_size != 0)
                return 0;

            for (uint32_t entry_offset = sizeof(struct Multiboot2MemoryMapTag);
                 entry_offset < size;
                 entry_offset += entry_size) {
                const uint8_t *entry = tag_bytes + entry_offset;
                uint64_t base = read_u64(entry);
                uint64_t length = read_u64(entry + 8);
                uint32_t memory_type = read_u32(entry + 16);
                if (memory_type != 1 || length == 0)
                    continue;

                uint64_t end = base + length;
                if (end < base)
                    end = OR_PHYSICAL_LIMIT;
                mark_free_range(base, end);
            }
            found_memory_map = 1;
        }

        if (type == 0)
            break;
        uint32_t aligned_size = (size + 7u) & ~7u;
        if (aligned_size < size || aligned_size > total_size - offset)
            return 0;
        offset += aligned_size;
    }

    if (!found_memory_map)
        return 0;

    mark_unavailable_range(
        multiboot_info_address,
        multiboot_info_address + total_size
    );

    offset = 8;
    while (offset <= total_size - sizeof(struct Multiboot2Tag)) {
        const uint8_t *tag_bytes = info + offset;
        uint32_t type = read_u32(tag_bytes);
        uint32_t size = read_u32(tag_bytes + 4);
        if (size < sizeof(struct Multiboot2Tag) ||
            size > total_size - offset)
            return 0;

        if (type == MULTIBOOT2_TAG_MODULE) {
            if (size < 16u)
                return 0;
            uint64_t module_start = read_u32(tag_bytes + 8);
            uint64_t module_end = read_u32(tag_bytes + 12);
            if (module_end < module_start)
                return 0;
            mark_unavailable_range(module_start, module_end);
        }

        if (type == 0)
            break;
        uint32_t aligned_size = (size + 7u) & ~7u;
        if (aligned_size < size || aligned_size > total_size - offset)
            return 0;
        offset += aligned_size;
    }

    if (free_pages == 0)
        return 0;
    allocator_ready = 1;
    return 1;
}

void *page_alloc(void)
{
    if (!allocator_ready || free_pages == 0)
        return 0;

    size_t start = next_page;
    for (size_t scanned = 0; scanned < OR_PHYSICAL_PAGE_COUNT; scanned++) {
        size_t index = start + scanned;
        if (index >= OR_PHYSICAL_PAGE_COUNT)
            index -= OR_PHYSICAL_PAGE_COUNT;
        if (page_state[index] != PAGE_FREE)
            continue;

        page_state[index] = PAGE_ALLOCATED;
        free_pages--;
        next_page = index + 1;
        if (next_page == OR_PHYSICAL_PAGE_COUNT)
            next_page = 0;

        uint8_t *page = (uint8_t *)(uintptr_t)(index * OR_PAGE_SIZE);
        for (size_t byte = 0; byte < OR_PAGE_SIZE; byte++)
            page[byte] = 0;
        return page;
    }

    return 0;
}

int page_free(void *page)
{
    uintptr_t address = (uintptr_t)page;
    if (!allocator_ready || !page ||
        (address & (OR_PAGE_SIZE - 1u)) != 0 ||
        address >= OR_PHYSICAL_LIMIT)
        return -1;

    size_t index = address / OR_PAGE_SIZE;
    if (page_state[index] != PAGE_ALLOCATED)
        return -1;

    page_state[index] = PAGE_FREE;
    free_pages++;
    if (index < next_page)
        next_page = index;
    return 0;
}

int page_reserve(uintptr_t address)
{
    if (!allocator_ready || (address & (OR_PAGE_SIZE - 1u)) != 0 ||
        address >= OR_PHYSICAL_LIMIT)
        return 0;

    size_t index = address / OR_PAGE_SIZE;
    if (page_state[index] != PAGE_FREE)
        return 0;

    page_state[index] = PAGE_RESERVED;
    free_pages--;
    return 1;
}

int page_unreserve(uintptr_t address)
{
    if (!allocator_ready || (address & (OR_PAGE_SIZE - 1u)) != 0 ||
        address >= OR_PHYSICAL_LIMIT)
        return 0;

    size_t index = address / OR_PAGE_SIZE;
    if (page_state[index] != PAGE_RESERVED)
        return 0;

    page_state[index] = PAGE_FREE;
    free_pages++;
    if (index < next_page)
        next_page = index;
    return 1;
}

int page_is_reserved(uintptr_t address)
{
    if (!allocator_ready || (address & (OR_PAGE_SIZE - 1u)) != 0 ||
        address >= OR_PHYSICAL_LIMIT)
        return 0;
    return page_state[address / OR_PAGE_SIZE] == PAGE_RESERVED;
}

size_t page_free_count(void)
{
    return free_pages;
}

int memory_range_valid(const void *address, size_t length)
{
    if (length == 0)
        return 1;
    if (!allocator_ready || !address)
        return 0;

    uintptr_t start = (uintptr_t)address;
    if (start >= OR_PHYSICAL_LIMIT ||
        length > OR_PHYSICAL_LIMIT - start)
        return 0;

    size_t first = start / OR_PAGE_SIZE;
    size_t last = (start + length - 1u) / OR_PAGE_SIZE;
    for (size_t page = first; page <= last; page++) {
        if (page_state[page] != PAGE_ALLOCATED)
            return 0;
    }
    return 1;
}

void *kmalloc(size_t size)
{
    if (!allocator_ready || size == 0 ||
        size > SIZE_MAX - KMALLOC_HEADER_SIZE - (OR_PAGE_SIZE - 1u))
        return 0;

    size_t pages =
        (size + KMALLOC_HEADER_SIZE + OR_PAGE_SIZE - 1u) / OR_PAGE_SIZE;
    if (pages == 0 || pages > OR_PHYSICAL_PAGE_COUNT ||
        pages > free_pages)
        return 0;

    size_t run_start = 0;
    size_t run_length = 0;
    size_t start = next_page;
    size_t previous = start;
    for (size_t scanned = 0; scanned < OR_PHYSICAL_PAGE_COUNT; scanned++) {
        size_t index = start + scanned;
        if (index >= OR_PHYSICAL_PAGE_COUNT)
            index -= OR_PHYSICAL_PAGE_COUNT;
        if (scanned != 0 && index < previous)
            run_length = 0;
        previous = index;

        if (page_state[index] == PAGE_FREE) {
            if (run_length == 0)
                run_start = index;
            run_length++;
            if (run_length == pages)
                break;
        } else {
            run_length = 0;
        }
    }
    if (run_length != pages)
        return 0;

    for (size_t i = 0; i < pages; i++) {
        size_t index = run_start + i;
        page_state[index] = PAGE_ALLOCATED;
        free_pages--;
        uint8_t *page = (uint8_t *)(uintptr_t)(index * OR_PAGE_SIZE);
        for (size_t byte = 0; byte < OR_PAGE_SIZE; byte++)
            page[byte] = 0;
    }
    next_page = run_start + pages;
    if (next_page >= OR_PHYSICAL_PAGE_COUNT)
        next_page %= OR_PHYSICAL_PAGE_COUNT;

    uint8_t *base = (uint8_t *)(uintptr_t)(run_start * OR_PAGE_SIZE);
    *(size_t *)base = pages;
    return base + KMALLOC_HEADER_SIZE;
}

void kfree(void *address)
{
    if (!address)
        return;

    uintptr_t result = (uintptr_t)address;
    if (!allocator_ready || result < KMALLOC_HEADER_SIZE)
        return;

    uintptr_t base_address = result - KMALLOC_HEADER_SIZE;
    if ((base_address & (OR_PAGE_SIZE - 1u)) != 0 ||
        base_address >= OR_PHYSICAL_LIMIT)
        return;

    size_t first = base_address / OR_PAGE_SIZE;
    size_t pages = *(size_t *)base_address;
    if (pages == 0 || pages > OR_PHYSICAL_PAGE_COUNT - first)
        return;
    for (size_t i = 0; i < pages; i++) {
        if (page_state[first + i] != PAGE_ALLOCATED)
            return;
    }

    for (size_t i = 0; i < pages; i++) {
        page_state[first + i] = PAGE_FREE;
        free_pages++;
    }
    if (first < next_page)
        next_page = first;
}
