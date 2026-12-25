#include <stdint.h>

#include "drivers/printf.h"
#include "core/memory.h"
#include "x86_64/rtc.h"
#include "drivers/keyboard.h"
#include "x86_64/gdt.h"
//#include "userland/shell/shell.h"
// #include "custom/text.h"
// #include "drivers/printf.h"
#include "exec/execute.h"
#include "fat/fat.h"
#include "x86_64/port.h"
#include "custom/boot.h"
#include "custom/text.h"
#include "drivers/framebuffer.h"
#include "exec/execute.h"
#include "fat/storage.h"
#include "core/type.h"
#include "syscall/diet/syscall.h"
#include <stdbool.h>

#ifdef ORTOS_ENABLE_MUSL_TESTS
#include "exec/execute.h"
#endif

#ifdef ORTOS_ENABLE_MEMORY_TESTS
int memory_phase1_test(void);
#endif

#ifdef ORTOS_ENABLE_MUSL_TESTS
static void musl_test_log(const char *text)
{
    while (*text) {
        char character = *text++;
        __asm__ volatile ("outb %b0, $0xE9" : : "a"(character));
    }
}

static void musl_test_log_exit_status(int status)
{
    char digits[10];
    unsigned int length = 0;
    unsigned int value = status < 0
        ? (unsigned int)(-(int64_t)status)
        : (unsigned int)status;
    if (status < 0)
        __asm__ volatile ("outb %b0, $0xE9" : : "a"('-'));
    do {
        digits[length++] = (char)('0' + value % 10);
        value /= 10;
    } while (value != 0);
    while (length != 0) {
        char character = digits[--length];
        __asm__ volatile ("outb %b0, $0xE9" : : "a"(character));
    }
}

static void musl_test_handle_keyboard(struct KeyboardEvent event)
{
    if (event.type == KEYBOARD_EVENT_TYPE_MAKE &&
        event.code == KEY_CODE_ENTER) {
        console_input_push('\n');
        printf_(NEWLINE);
    } else {
        en_us_handle_input(event);
    }
}
#endif

struct multiboot2_tag {
    uint32_t type;
    uint32_t size;
};

struct multiboot2_framebuffer_tag {
    uint32_t type;
    uint32_t size;
    uint64_t address;
    uint32_t pitch;
    uint32_t width;
    uint32_t height;
    uint8_t bpp;
    uint8_t framebuffer_type;
    uint16_t reserved;
};

static bool parse_framebuffer_tag(uint64_t multiboot_info_addr)
{
    uint8_t *info = (uint8_t *)(uintptr_t)multiboot_info_addr;
    uint32_t total_size = *(uint32_t *)info;
    uint8_t *tag = info + 8;

    while ((uint32_t)(tag - info) + 8 <= total_size) {
        struct multiboot2_tag *entry =
            (struct multiboot2_tag *)(uintptr_t)tag;

        if (entry->type == 0) {
            break;
        }

        if (entry->type == 8) {
            struct multiboot2_framebuffer_tag *framebuffer =
                (struct multiboot2_framebuffer_tag *)(uintptr_t)tag;

            return framebuffer_init(framebuffer->address,
                                    framebuffer->pitch,
                                    framebuffer->width,
                                    framebuffer->height,
                                    (uint8_t)framebuffer->bpp);
        }

        if (entry->size < 8) {
            break;
        }
        tag += (entry->size + 7u) & ~7u;
    }

    return false;
}



void kmain(uint64_t multiboot_magic,
           uint64_t multiboot_info_addr, int64_t)
{
    bool graphical_boot_screen = true;

    if (multiboot_magic == 0x36d76289u &&
        multiboot_info_addr != 0)
    {
        bool framebuffer_available =
            parse_framebuffer_tag(multiboot_info_addr);
        console_clear();
        graphical_boot_screen =
            graphical_boot_screen && framebuffer_available && boot_screen_init();

        if (graphical_boot_screen) {
            boot_screen_update(5, "Starting kernel...");
            boot_screen_wait_one_second();
        } else {
            printf_(ANSI_MAGENTA "#####################################################\n" RESET);
            printf_(ANSI_MAGENTA "####           ORTOS             v3.4.8          ####\n" RESET);
            printf_(ANSI_GREEN "#### Copyright (c) 2026 Yuhithan and DEV-TOOLS1. ####\n" RESET);
            printf_(ANSI_GREEN "####                   MIT                       ####\n" RESET);
            printf_(ANSI_GREEN "#####################################################\n" RESET);
        }
    }
    else
    {
        printf_(ANSI_RED "ERROR: invalid multiboot2 information.\n" RESET);
        halt();
    }
    gdt_init();
    diet_syscall_init();
    if (graphical_boot_screen) {
        boot_screen_update(10, "Initializing memory...");
        boot_screen_wait_one_second();
    }
    if (!memory_init(multiboot_info_addr)) {
        printf_(ANSI_RED "ERROR: Multiboot memory map unavailable.\n" RESET);
        halt();
    }
    if (graphical_boot_screen) {
        boot_screen_update(20, "Memory initialized");
        boot_screen_wait_one_second();
    }
#ifdef ORTOS_ENABLE_MEMORY_TESTS
    if (graphical_boot_screen) {
        boot_screen_update(20, "Running memory tests...");
        boot_screen_wait_one_second();
    }
    if (!memory_phase1_test())
        halt();
    if (graphical_boot_screen) {
        boot_screen_update(30, "Memory tests passed");
        boot_screen_wait_one_second();
    }
#endif
    if (graphical_boot_screen) {
        boot_screen_update(40, "Initializing storage...");
        boot_screen_wait_one_second();
    }
    bool storage_available = storage_init();
    if (!storage_available) {
        printf_(ANSI_RED "Storage unavailable; continuing without FAT.\n" RESET);
    }
    if (graphical_boot_screen) {
        boot_screen_update(50, storage_available
                                   ? "Storage ready"
                                   : "Continuing without storage");
        boot_screen_wait_one_second();
    }
#ifdef ORTOS_ENABLE_MUSL_TESTS
    keyboard_init();
    keyboard_set_handler(musl_test_handle_keyboard);
    int musl_exit_status = -1;
    if (!storage_available) {
        musl_test_log("MUSL:STORAGE_FAIL\n");
    } else {
        musl_test_log("MUSL:EXEC_START\n");
    }
    int musl_exec_result = storage_available
        ? elf_exec_file("/MUSL.ELF", &musl_exit_status)
        : -1;
    if (musl_exec_result == 0 && musl_exit_status == 0) {
        musl_test_log("MUSL:PASS\n");
    } else if (musl_exec_result != 0) {
        musl_test_log("MUSL:EXEC_FAIL\n");
    } else {
        musl_test_log("MUSL:EXIT_FAIL status=");
        musl_test_log_exit_status(musl_exit_status);
        musl_test_log("\n");
    }
    for (;;)
        __asm__ volatile ("cli; hlt");
#endif
    //keyboard_set_handler(handle_input);
    if (graphical_boot_screen) {
        boot_screen_update(92, "Initializing keyboard...");
        boot_screen_wait_one_second();
    }
    keyboard_init();
    keyboard_set_handler(en_us_handle_input);
#ifdef ORTOS_ENABLE_INPUT_DEBUG
    printf_("Input debug: keyboard IRQ handler ready.\n");
#endif

    if (graphical_boot_screen) {
        boot_screen_update(100, "Starting shell...");
        boot_screen_wait_one_second();
        console_clear();
    }
    printf_("Orange Tea OS kernel\n");
    printf_("Multiboot2 information received.\n");
    //shell_loop();
    int exit_status;
    if (elf_exec_file("/bin/shell.elf", &exit_status) != 0) {
        printf_("Failed to execute /bin/shell.elf\n");
    } else {
        printf_("Shell exited with status %d\n", exit_status);
    }
    halt();
}
