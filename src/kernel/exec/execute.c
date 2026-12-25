#include <stddef.h>
#include <stdint.h>

#include "core/memory.h"
#include "drivers/printf.h"
#include "exec/address_space.h"
#include "exec/elf.h"
#include "exec/execute.h"
#include "exec/syscall.h"
#include "fat/fat.h"
#include "fat/storage.h"
#include "custom/text.h"
#include "x86_64/gdt.h"

#define EXEC_DYN_LOAD_BIAS UINT64_C(0x40000000)
#define EXEC_MAX_WRITE_SIZE 65536u
#define EXEC_MAX_FD_COUNT 10u
#define EXEC_MAX_IOV_COUNT 16u
#define EXEC_MAX_PATH_SIZE 256u

#define EXEC_EAGAIN 11
#define EXEC_EBADF 9
#define EXEC_EFAULT 14
#define EXEC_EINVAL 22
#define EXEC_EISDIR 21
#define EXEC_EMFILE 24
#define EXEC_ENAMETOOLONG 36
#define EXEC_ENOENT 2
#define EXEC_ENOSYS 38
#define EXEC_ENOMEM 12
#define EXEC_EROFS 30

#define DIET_NR_READ 0
#define DIET_NR_WRITE 1
#define DIET_NR_OPEN 2
#define DIET_NR_CLOSE 3
#define DIET_NR_READV 19
#define DIET_NR_WRITEV 20
#define DIET_NR_POLL 7
#define DIET_NR_MMAP 9
#define DIET_NR_MUNMAP 11
#define DIET_NR_BRK 12
#define DIET_NR_GETPID 39
#define DIET_NR_EXIT 60
#define DIET_NR_ARCH_PRCTL 158
#define DIET_NR_SET_TID_ADDRESS 218
#define DIET_NR_EXIT_GROUP 231
#define DIET_NR_OPENAT 257

#define DIET_AT_FDCWD (-100)
#define DIET_ARCH_SET_FS UINT64_C(0x1002)
#define DIET_ARCH_GET_FS UINT64_C(0x1003)
#define DIET_FS_BASE_MSR UINT32_C(0xC0000100)

#define EXEC_AT_NULL 0
#define EXEC_AT_PHDR 3
#define EXEC_AT_PHENT 4
#define EXEC_AT_PHNUM 5
#define EXEC_AT_PAGESZ 6
#define EXEC_AT_BASE 7
#define EXEC_AT_ENTRY 9
#define EXEC_AT_UID 11
#define EXEC_AT_EUID 12
#define EXEC_AT_GID 13
#define EXEC_AT_EGID 14
#define EXEC_AT_SECURE 23
#define EXEC_AT_EXECFN 31

#define EXEC_AUX_ENTRY_COUNT 13u
#define EXEC_INITIAL_STACK_WORDS (1u + 2u + 1u + EXEC_AUX_ENTRY_COUNT * 2u)

static ElfAddressSpace *running_address_space;
static FAT_File *open_files[EXEC_MAX_FD_COUNT];
static uint8_t standard_descriptors[3];
static uint64_t thread_exit_address;

struct ExecIovec {
    uint64_t base;
    uint64_t length;
};

extern int x86_64_user_enter(
    uint64_t entry_point,
    uint64_t user_stack,
    uint64_t page_table
);
extern void x86_64_user_leave(int status) __attribute__((noreturn));

static void copy_bytes(void *destination, const void *source, size_t size)
{
    uint8_t *dst = destination;
    const uint8_t *src = source;

    for (size_t i = 0; i < size; i++)
        dst[i] = src[i];
}

static size_t string_length(const char *text)
{
    size_t length = 0;
    while (text[length] != '\0')
        length++;
    return length;
}

static int build_initial_stack(
    ElfAddressSpace *space,
    const char *path,
    const ElfLoadResult *image,
    uint64_t *stack_pointer
)
{
    size_t path_size = string_length(path) + 1;
    uint64_t stack_bottom =
        EXEC_USER_STACK_TOP - EXEC_USER_STACK_SIZE;
    if (path_size > EXEC_USER_STACK_SIZE ||
        EXEC_USER_STACK_TOP < path_size)
        return 0;

    uint64_t path_address = EXEC_USER_STACK_TOP - path_size;
    if (!elf_address_space_copy_to(
            space,
            path_address,
            path,
            path_size))
        return 0;

    uint64_t words[EXEC_INITIAL_STACK_WORDS];
    size_t word_count = 0;
    words[word_count++] = 1;
    words[word_count++] = path_address;
    words[word_count++] = 0;
    words[word_count++] = 0;

#define APPEND_AUXILIARY(type, value) \
    do { \
        words[word_count++] = (type); \
        words[word_count++] = (value); \
    } while (0)
    APPEND_AUXILIARY(EXEC_AT_PHDR, image->program_headers);
    APPEND_AUXILIARY(EXEC_AT_PHENT, image->program_header_size);
    APPEND_AUXILIARY(EXEC_AT_PHNUM, image->program_header_count);
    APPEND_AUXILIARY(EXEC_AT_PAGESZ, OR_PAGE_SIZE);
    APPEND_AUXILIARY(EXEC_AT_BASE, 0);
    APPEND_AUXILIARY(EXEC_AT_ENTRY, image->entry_point);
    APPEND_AUXILIARY(EXEC_AT_EXECFN, path_address);
    APPEND_AUXILIARY(EXEC_AT_UID, 0);
    APPEND_AUXILIARY(EXEC_AT_EUID, 0);
    APPEND_AUXILIARY(EXEC_AT_GID, 0);
    APPEND_AUXILIARY(EXEC_AT_EGID, 0);
    APPEND_AUXILIARY(EXEC_AT_SECURE, 0);
    APPEND_AUXILIARY(EXEC_AT_NULL, 0);
#undef APPEND_AUXILIARY

    uint64_t stack_bytes = word_count * sizeof(words[0]);
    if (path_address < stack_bottom + stack_bytes)
        return 0;
    uint64_t initial_stack =
        (path_address - stack_bytes) & ~UINT64_C(0xF);
    if (initial_stack < stack_bottom ||
        !elf_address_space_copy_to(
            space,
            initial_stack,
            words,
            (size_t)stack_bytes))
        return 0;

    *stack_pointer = initial_stack;
    return 1;
}

static int copy_user_string(
    ElfAddressSpace *space,
    uint64_t address,
    char *destination,
    size_t capacity
)
{
    for (size_t i = 0; i < capacity; i++) {
        if (address > UINT64_MAX - i ||
            !elf_address_space_copy_from_user(
                space,
                &destination[i],
                address + i,
                1))
            return -EXEC_EFAULT;
        if (destination[i] == '\0')
            return (int)i;
    }
    return -EXEC_ENAMETOOLONG;
}

static FAT_File *file_for_descriptor(int descriptor)
{
    if (descriptor < 3 ||
        (size_t)(descriptor - 3) >= EXEC_MAX_FD_COUNT)
        return 0;
    return open_files[descriptor - 3];
}

static int descriptor_is_open(int descriptor)
{
    if (descriptor >= 0 && descriptor < 3)
        return standard_descriptors[descriptor] != 0;
    return file_for_descriptor(descriptor) != 0;
}

static void close_process_files(void)
{
    for (size_t i = 0; i < EXEC_MAX_FD_COUNT; i++) {
        if (open_files[i]) {
            FAT_Close(open_files[i]);
            open_files[i] = 0;
        }
    }
    for (size_t i = 0; i < 3; i++)
        standard_descriptors[i] = 0;
    thread_exit_address = 0;
}

static uint64_t syscall_openat(
    int directory_descriptor,
    uint64_t user_path,
    int flags
)
{
    if (directory_descriptor != -100)
        return (uint64_t)-EXEC_EBADF;
    if ((flags & 3) != 0)
        return (uint64_t)-EXEC_EROFS;
    if ((flags & ~0x80000) != 0)
        return (uint64_t)-EXEC_EINVAL;

    char path[EXEC_MAX_PATH_SIZE];
    int path_length = copy_user_string(
        running_address_space,
        user_path,
        path,
        sizeof(path)
    );
    if (path_length < 0)
        return (uint64_t)path_length;

    DISK *disk = storage_get_disk();
    if (!disk)
        return (uint64_t)-19;

    FAT_File *file = FAT_Open(disk, path);
    if (!file)
        return (uint64_t)-EXEC_ENOENT;
    if (file->IsDirectory) {
        FAT_Close(file);
        return (uint64_t)-EXEC_EISDIR;
    }

    int handle = file->Handle;
    if (handle < 0 || (size_t)handle >= EXEC_MAX_FD_COUNT ||
        open_files[handle]) {
        FAT_Close(file);
        return (uint64_t)-EXEC_EMFILE;
    }
    open_files[handle] = file;
    return (uint64_t)(handle + 3);
}

static uint64_t syscall_read(
    int descriptor,
    uint64_t user_buffer,
    uint64_t length
)
{
    if (!descriptor_is_open(descriptor))
        return (uint64_t)-EXEC_EBADF;
    if (length > EXEC_MAX_WRITE_SIZE)
        return (uint64_t)-EXEC_EINVAL;
    if (length == 0)
        return 0;
    if (descriptor == 0) {
#ifdef ORTOS_ENABLE_INPUT_DEBUG
        printf_("Input debug: stdin read requested=%llu bytes.\n",
                (unsigned long long)length);
#endif
        uint8_t input[128];
        size_t count = 0;
        size_t limit = length < sizeof(input) ? (size_t)length : sizeof(input);

        while (count < limit) {
            int character = getchar();
            input[count++] = (uint8_t)character;
            if (character == '\n')
                break;
        }
        if (!elf_address_space_copy_to(
                running_address_space,
                user_buffer,
                input,
                count))
            return (uint64_t)-EXEC_EFAULT;
#ifdef ORTOS_ENABLE_INPUT_DEBUG
        printf_("Input debug: stdin returned=%llu bytes.\n",
                (unsigned long long)count);
#endif
        return count;
    }

    FAT_File *file = file_for_descriptor(descriptor);
    if (!file)
        return (uint64_t)-EXEC_EBADF;
    DISK *disk = storage_get_disk();
    if (!disk)
        return (uint64_t)-EXEC_ENOSYS;

    uint8_t buffer[128];
    size_t remaining = (size_t)length;
    size_t total = 0;
    uint64_t destination = user_buffer;
    while (remaining != 0) {
        uint32_t chunk = remaining < sizeof(buffer)
            ? (uint32_t)remaining
            : (uint32_t)sizeof(buffer);
        uint32_t count = FAT_Read(disk, file, chunk, buffer);
        if (count == 0)
            break;
        if (!elf_address_space_copy_to(
                running_address_space,
                destination,
                buffer,
                count))
            return total != 0 ? total : (uint64_t)-EXEC_EFAULT;
        destination += count;
        remaining -= count;
        total += count;
        if (count < chunk)
            break;
    }
    return total;
}

static uint64_t syscall_write(
    int descriptor,
    uint64_t user_buffer,
    uint64_t length
)
{
    if (descriptor != 1 && descriptor != 2)
        return (uint64_t)-EXEC_EBADF;
    if (!descriptor_is_open(descriptor))
        return (uint64_t)-EXEC_EBADF;
    if (length > EXEC_MAX_WRITE_SIZE)
        return (uint64_t)-EXEC_EINVAL;

    uint8_t buffer[128];
    size_t remaining = (size_t)length;
    uint64_t source = user_buffer;
    size_t written = 0;
    while (remaining != 0) {
        size_t chunk = remaining < sizeof(buffer)
            ? remaining
            : sizeof(buffer);
        if (!elf_address_space_copy_from_user(
                running_address_space,
                buffer,
                source,
                chunk))
            return written != 0 ? written : (uint64_t)-EXEC_EFAULT;

        for (size_t i = 0; i < chunk; i++)
            printf_("%c", (int)buffer[i]);
        source += chunk;
        remaining -= chunk;
        written += chunk;
    }
    return written;
}

static int copy_user_iovec(
    uint64_t user_iovecs,
    size_t index,
    struct ExecIovec *iovec
)
{
    uint64_t offset = index * sizeof(*iovec);
    if (user_iovecs > UINT64_MAX - offset)
        return 0;
    return elf_address_space_copy_from_user(
        running_address_space,
        iovec,
        user_iovecs + offset,
        sizeof(*iovec)
    );
}

static uint64_t syscall_readv(
    int descriptor,
    uint64_t user_iovecs,
    int iovec_count
)
{
    if (!descriptor_is_open(descriptor))
        return (uint64_t)-EXEC_EBADF;
    if (iovec_count < 0 || iovec_count > (int)EXEC_MAX_IOV_COUNT)
        return (uint64_t)-EXEC_EINVAL;

    size_t total = 0;
    for (int i = 0; i < iovec_count; i++) {
        struct ExecIovec iovec;
        if (!copy_user_iovec(user_iovecs, (size_t)i, &iovec))
            return total != 0 ? total : (uint64_t)-EXEC_EFAULT;
        if (iovec.length > EXEC_MAX_WRITE_SIZE - total)
            return total != 0 ? total : (uint64_t)-EXEC_EINVAL;
        if (iovec.length == 0)
            continue;

        uint64_t count = syscall_read(
            descriptor,
            iovec.base,
            iovec.length
        );
        if ((int64_t)count < 0)
            return total != 0 ? total : count;
        total += (size_t)count;
        if (count < iovec.length)
            break;
    }
    return total;
}

static uint64_t syscall_writev(
    int descriptor,
    uint64_t user_iovecs,
    int iovec_count
)
{
    if (!descriptor_is_open(descriptor))
        return (uint64_t)-EXEC_EBADF;
    if (iovec_count < 0 || iovec_count > (int)EXEC_MAX_IOV_COUNT)
        return (uint64_t)-EXEC_EINVAL;

    size_t total = 0;
    for (int i = 0; i < iovec_count; i++) {
        struct ExecIovec iovec;
        if (!copy_user_iovec(user_iovecs, (size_t)i, &iovec))
            return total != 0 ? total : (uint64_t)-EXEC_EFAULT;
        if (iovec.length > EXEC_MAX_WRITE_SIZE - total)
            return total != 0 ? total : (uint64_t)-EXEC_EINVAL;
        if (iovec.length == 0)
            continue;

        uint64_t count = syscall_write(
            descriptor,
            iovec.base,
            iovec.length
        );
        if ((int64_t)count < 0)
            return total != 0 ? total : count;
        total += (size_t)count;
        if (count < iovec.length)
            break;
    }
    return total;
}

static uint64_t syscall_mmap(
    uint64_t address,
    uint64_t length,
    uint64_t protection,
    uint64_t flags,
    int descriptor,
    uint64_t offset
)
{
    const uint64_t map_private = UINT64_C(0x02);
    const uint64_t map_fixed = UINT64_C(0x10);
    const uint64_t map_anonymous = UINT64_C(0x20);
    const uint64_t supported_flags =
        map_private | map_fixed | map_anonymous;
    if ((flags & (map_private | map_anonymous)) !=
            (map_private | map_anonymous) ||
        (flags & ~supported_flags) != 0 ||
        descriptor != -1 || offset != 0 ||
        (protection & ~UINT64_C(0x7)) != 0)
        return (uint64_t)-EXEC_EINVAL;

    uint32_t segment_flags = 0;
    if ((protection & UINT64_C(0x1)) != 0)
        segment_flags |= PF_R;
    if ((protection & UINT64_C(0x2)) != 0)
        segment_flags |= PF_W;
    if ((protection & UINT64_C(0x4)) != 0)
        segment_flags |= PF_X;

    uint64_t mapped_address = 0;
    if (!elf_address_space_mmap(
            running_address_space,
            address,
            (size_t)length,
            segment_flags,
            (flags & map_fixed) != 0,
            &mapped_address))
        return (uint64_t)-EXEC_ENOMEM;
    return mapped_address;
}

static uint64_t syscall_poll(
    uint64_t user_descriptors,
    uint64_t count,
    int timeout
)
{
    struct ExecPollFd {
        int32_t descriptor;
        int16_t events;
        int16_t returned_events;
    };
    struct ExecPollFd descriptors[16];
    if (count > sizeof(descriptors) / sizeof(descriptors[0]) ||
        timeout != 0)
        return (uint64_t)-EXEC_ENOSYS;
    if (count != 0 &&
        !elf_address_space_copy_from_user(
            running_address_space,
            descriptors,
            user_descriptors,
            (size_t)count * sizeof(descriptors[0])))
        return (uint64_t)-EXEC_EFAULT;

    uint64_t ready_count = 0;
    for (size_t i = 0; i < count; i++) {
        descriptors[i].returned_events = 0;
        if (!descriptor_is_open(descriptors[i].descriptor)) {
            descriptors[i].returned_events = 0x20;
        } else if (descriptors[i].descriptor == 1 ||
                   descriptors[i].descriptor == 2) {
            if ((descriptors[i].events & 0x004) != 0)
                descriptors[i].returned_events = 0x004;
        } else if (descriptors[i].descriptor >= 3 &&
                   (descriptors[i].events & 0x001) != 0) {
            FAT_File *file = file_for_descriptor(
                descriptors[i].descriptor
            );
            if (file && file->Position < file->Size)
                descriptors[i].returned_events = 0x001;
        }
        if (descriptors[i].returned_events != 0)
            ready_count++;
    }

    if (count != 0 &&
        !elf_address_space_copy_to(
            running_address_space,
            user_descriptors,
            descriptors,
            (size_t)count * sizeof(descriptors[0])))
        return (uint64_t)-EXEC_EFAULT;
    return ready_count;
}

static int set_user_fs_base(uint64_t address)
{
    uint8_t value;
    if (!elf_address_space_copy_from_user(
            running_address_space,
            &value,
            address,
            sizeof(value)))
        return 0;

    __asm__ volatile (
        "wrmsr"
        :
        : "c"(DIET_FS_BASE_MSR),
          "a"((uint32_t)address),
          "d"((uint32_t)(address >> 32))
        : "memory"
    );
    return 1;
}

static uint64_t get_user_fs_base(uint64_t user_address)
{
    uint32_t low;
    uint32_t high;
    __asm__ volatile (
        "rdmsr"
        : "=a"(low), "=d"(high)
        : "c"(DIET_FS_BASE_MSR)
    );

    uint64_t address = ((uint64_t)high << 32) | low;
    if (!elf_address_space_copy_to(
            running_address_space,
            user_address,
            &address,
            sizeof(address)))
        return (uint64_t)-EXEC_EFAULT;
    return 0;
}

static int set_thread_exit_address(uint64_t address)
{
    uint32_t value;
    if (!elf_address_space_copy_from_user(
            running_address_space,
            &value,
            address,
            sizeof(value)))
        return 0;
    thread_exit_address = address;
    return 1;
}

static void clear_thread_exit_address(void)
{
    if (thread_exit_address != 0) {
        uint32_t cleared = 0;
        (void)elf_address_space_copy_to(
            running_address_space,
            thread_exit_address,
            &cleared,
            sizeof(cleared)
        );
        thread_exit_address = 0;
    }
}

int elf_exec_file(const char *path, int *exit_status)
{
    if (!path || !exit_status)
        return -1;

    DISK *disk = storage_get_disk();
    if (!disk) {
        printf_("Storage is not mounted.\n");
        return -1;
    }

    FAT_File *file = FAT_Open(disk, path);
    if (!file) {
        printf_("Executable could not be opened.\n");
        return -1;
    }
    if (file->IsDirectory) {
        printf_("%s is a directory.\n", path);
        FAT_Close(file);
        return -1;
    }
    if (file->Size == 0) {
        printf_("Executable is empty.\n");
        FAT_Close(file);
        return -1;
    }

    size_t file_size = file->Size;
    uint8_t *image = kmalloc(file_size);
    if (!image) {
        printf_("Not enough memory to read executable.\n");
        FAT_Close(file);
        return -1;
    }

    size_t bytes_read = 0;
    while (bytes_read < file_size) {
        uint32_t remaining = (uint32_t)(file_size - bytes_read);
        uint32_t count = FAT_Read(
            disk,
            file,
            remaining,
            image + bytes_read
        );
        if (count == 0 || count > remaining)
            break;
        bytes_read += count;
    }
    FAT_Close(file);

    if (bytes_read != file_size) {
        printf_("Could not read the complete executable.\n");
        kfree(image);
        return -1;
    }

    uint64_t load_bias = 0;
    if (file_size >= sizeof(Elf64_Ehdr)) {
        Elf64_Ehdr header;
        copy_bytes(&header, image, sizeof(header));
        if (header.e_type == ET_DYN)
            load_bias = EXEC_DYN_LOAD_BIAS;
    }

    ElfAddressSpace address_space = {0};
    if (!elf_address_space_create(&address_space)) {
        printf_("Could not create an address space.\n");
        kfree(image);
        return -1;
    }

    ElfLoadOps ops = {
        .context = &address_space,
        .load_bias = load_bias,
        .map_segment = elf_address_space_map_segment,
        .copy_to = elf_address_space_copy_to,
        .zero = elf_address_space_zero
    };
    ElfLoadResult result;
    int load_result = elf_load(image, file_size, &ops, &result);
    kfree(image);
    if (load_result != 0) {
        printf_("Executable is invalid or unsupported (%d).\n", load_result);
        elf_address_space_destroy(&address_space);
        return -1;
    }

    if (!elf_address_space_set_brk(&address_space, result.image_end)) {
        printf_("Could not initialize the program heap.\n");
        elf_address_space_destroy(&address_space);
        return -1;
    }

    uint64_t stack_base = EXEC_USER_STACK_TOP - EXEC_USER_STACK_SIZE;
    if (!elf_address_space_map_segment(
            &address_space,
            stack_base,
            EXEC_USER_STACK_SIZE,
            PF_R | PF_W)) {
        printf_("Could not allocate the program stack.\n");
        elf_address_space_destroy(&address_space);
        return -1;
    }

    uint64_t user_stack;
    if (!build_initial_stack(
            &address_space,
            path,
            &result,
            &user_stack)) {
        printf_("Could not initialize the program stack.\n");
        elf_address_space_destroy(&address_space);
        return -1;
    }

    close_process_files();
    standard_descriptors[0] = 1;
    standard_descriptors[1] = 1;
    standard_descriptors[2] = 1;
    thread_exit_address = 0;
    running_address_space = &address_space;
    *exit_status = x86_64_user_enter(
        result.entry_point,
        user_stack,
        elf_address_space_root(&address_space)
    );
    running_address_space = 0;
    elf_address_space_destroy(&address_space);
    return 0;
}

uint64_t elf_exec_syscall_dispatch(
    uint64_t number,
    uint64_t argument0,
    uint64_t argument1,
    uint64_t argument2,
    uint64_t argument3,
    uint64_t argument4,
    uint64_t argument5
)
{
    if (!running_address_space)
        return (uint64_t)-EXEC_ENOSYS;

    if (number == ORTOS_SYSCALL_EXIT ||
        number == ORTOS_SYSCALL_EXIT_GROUP) {
        clear_thread_exit_address();
        close_process_files();
        running_address_space = 0;
        x86_64_user_leave((int)argument0);
    }

    if (number == ORTOS_SYSCALL_WRITE)
        return syscall_write(
            (int)argument0,
            argument1,
            argument2
        );
    if (number == ORTOS_SYSCALL_READ)
        return syscall_read(
            (int)argument0,
            argument1,
            argument2
        );
    if (number == ORTOS_SYSCALL_READV)
        return syscall_readv(
            (int)argument0,
            argument1,
            (int)argument2
        );
    if (number == ORTOS_SYSCALL_WRITEV)
        return syscall_writev(
            (int)argument0,
            argument1,
            (int)argument2
        );
    if (number == ORTOS_SYSCALL_OPENAT)
        return syscall_openat(
            (int)argument0,
            argument1,
            (int)argument2
        );
    if (number == ORTOS_SYSCALL_CLOSE) {
        int descriptor = (int)argument0;
        if (descriptor >= 0 && descriptor < 3) {
            if (!standard_descriptors[descriptor])
                return (uint64_t)-EXEC_EBADF;
            standard_descriptors[descriptor] = 0;
            return 0;
        }
        FAT_File *file = file_for_descriptor(descriptor);
        if (!file)
            return (uint64_t)-EXEC_EBADF;
        FAT_Close(file);
        open_files[descriptor - 3] = 0;
        return 0;
    }
    if (number == ORTOS_SYSCALL_MMAP)
        return syscall_mmap(
            argument0,
            argument1,
            argument2,
            argument3,
            (int)argument4,
            argument5
        );
    if (number == ORTOS_SYSCALL_MUNMAP)
        return elf_address_space_munmap(
            running_address_space,
            argument0,
            (size_t)argument1
        ) ? 0 : (uint64_t)-EXEC_EINVAL;
    if (number == ORTOS_SYSCALL_BRK) {
        uint64_t current_break = 0;
        if (!elf_address_space_brk(
                running_address_space,
                argument0,
                &current_break) &&
            current_break == 0)
            return (uint64_t)-EXEC_ENOMEM;
        return current_break;
    }
    if (number == ORTOS_SYSCALL_GETPID)
        return 1;
    if (number == ORTOS_SYSCALL_POLL)
        return syscall_poll(
            argument0,
            argument1,
            (int)argument2
        );
    if (number == ORTOS_SYSCALL_SET_FS)
        return set_user_fs_base(argument0)
            ? 1
            : (uint64_t)-EXEC_EFAULT;
    if (number == ORTOS_SYSCALL_SET_TID_ADDRESS)
        return set_thread_exit_address(argument0)
            ? 1
            : (uint64_t)-EXEC_EFAULT;
    if (number == ORTOS_SYSCALL_CLOCK_GETTIME)
        return (uint64_t)-EXEC_ENOSYS;

    return (uint64_t)-EXEC_ENOSYS;
}

uint64_t elf_exec_diet_syscall_dispatch(
    uint64_t number,
    uint64_t argument0,
    uint64_t argument1,
    uint64_t argument2,
    uint64_t argument3,
    uint64_t argument4,
    uint64_t argument5
)
{
    if (!running_address_space)
        return (uint64_t)-EXEC_ENOSYS;

    if (number == DIET_NR_ARCH_PRCTL) {
        if (argument0 == DIET_ARCH_SET_FS) {
            uint64_t result = elf_exec_syscall_dispatch(
                ORTOS_SYSCALL_SET_FS,
                argument1,
                0,
                0,
                0,
                0,
                0
            );
            return result == 1 ? 0 : result;
        }
        if (argument0 == DIET_ARCH_GET_FS)
            return get_user_fs_base(argument1);
        return (uint64_t)-EXEC_EINVAL;
    }

    if (number == DIET_NR_OPEN) {
        argument2 = argument1;
        argument1 = argument0;
        argument0 = (uint64_t)(int64_t)DIET_AT_FDCWD;
        number = ORTOS_SYSCALL_OPENAT;
    } else if (number == DIET_NR_OPENAT) {
        number = ORTOS_SYSCALL_OPENAT;
    } else if (number == DIET_NR_READ) {
        number = ORTOS_SYSCALL_READ;
    } else if (number == DIET_NR_WRITE) {
        number = ORTOS_SYSCALL_WRITE;
    } else if (number == DIET_NR_CLOSE) {
        number = ORTOS_SYSCALL_CLOSE;
    } else if (number == DIET_NR_READV) {
        number = ORTOS_SYSCALL_READV;
    } else if (number == DIET_NR_WRITEV) {
        number = ORTOS_SYSCALL_WRITEV;
    } else if (number == DIET_NR_POLL) {
        number = ORTOS_SYSCALL_POLL;
    } else if (number == DIET_NR_MMAP) {
        number = ORTOS_SYSCALL_MMAP;
    } else if (number == DIET_NR_MUNMAP) {
        number = ORTOS_SYSCALL_MUNMAP;
    } else if (number == DIET_NR_BRK) {
        number = ORTOS_SYSCALL_BRK;
    } else if (number == DIET_NR_GETPID) {
        number = ORTOS_SYSCALL_GETPID;
    } else if (number == DIET_NR_EXIT) {
        number = ORTOS_SYSCALL_EXIT;
    } else if (number == DIET_NR_EXIT_GROUP) {
        number = ORTOS_SYSCALL_EXIT_GROUP;
    } else if (number == DIET_NR_SET_TID_ADDRESS) {
        number = ORTOS_SYSCALL_SET_TID_ADDRESS;
    } else {
        return (uint64_t)-EXEC_ENOSYS;
    }

    return elf_exec_syscall_dispatch(
        number,
        argument0,
        argument1,
        argument2,
        argument3,
        argument4,
        argument5
    );
}

void elf_exec_user_fault(uint64_t vector)
{
    printf_("User executable faulted (vector %u).\n", (unsigned int)vector);
    if (running_address_space) {
        close_process_files();
        running_address_space = 0;
        x86_64_user_leave(128 + (int)vector);
    }

    __asm__ volatile ("cli");
    for (;;)
        __asm__ volatile ("hlt");
}
