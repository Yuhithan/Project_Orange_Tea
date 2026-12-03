#pragma once

#include <stddef.h>
#include <stdint.h>

#define OR_PAGE_SIZE 4096u

/* Manages identity-mapped physical memory below 4 GiB from the Multiboot map. */
int memory_init(uint64_t multiboot_info_address);
void *page_alloc(void);
int page_free(void *page);
int page_reserve(uintptr_t address);
int page_unreserve(uintptr_t address);
int page_is_reserved(uintptr_t address);
size_t page_free_count(void);
int memory_range_valid(const void *address, size_t length);
void *kmalloc(size_t size);
void kfree(void *address);
