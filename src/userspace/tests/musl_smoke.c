#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/syscall.h>
#include <unistd.h>

static __thread int tls_value = 41;

int main(int argc, char **argv)
{
    if (argc != 1 || !argv || !argv[0])
        return 1;

    tls_value++;
    if (tls_value != 42)
        return 2;

    char *allocation = malloc(64);
    if (!allocation)
        return 3;
    strcpy(allocation, "musl malloc works");
    if (strcmp(allocation, "musl malloc works") != 0)
        return 4;
    free(allocation);

    void *mapping = mmap(
        0,
        4096,
        PROT_READ | PROT_WRITE,
        MAP_PRIVATE | MAP_ANONYMOUS,
        -1,
        0
    );
    if (mapping == MAP_FAILED)
        return 5;
    ((volatile uint8_t *)mapping)[0] = 0xA5;
    if (((volatile uint8_t *)mapping)[0] != 0xA5 ||
        munmap(mapping, 4096) != 0)
        return 6;

    void *old_break = (void *)syscall(SYS_brk, 0);
    if (!old_break || old_break == (void *)-1)
        return 7;
    void *new_break = (uint8_t *)old_break + 4096;
    if ((void *)syscall(SYS_brk, new_break) != new_break ||
        (void *)syscall(SYS_brk, old_break) != old_break)
        return 8;

    int descriptor = open("/DATA.TXT", O_RDONLY);
    if (descriptor < 0)
        return 9;
    char file_contents[32] = {0};
    ssize_t file_length = read(
        descriptor,
        file_contents,
        sizeof(file_contents) - 1
    );
    if (close(descriptor) != 0)
        return 10;
    if (file_length != 16 ||
        memcmp(file_contents, "ORTos file test\n", 16) != 0)
        return 11;

    if (printf("ORTos musl smoke passed: %s\n", argv[0]) < 0)
        return 12;
    return 0;
}
