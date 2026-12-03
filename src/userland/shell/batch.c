#include "userland/shell/batch.h"

#include "custom/text.h"
#include "drivers/printf.h"
#include "exec/execute.h"
#include "fat/fat.h"
#include "fat/storage.h"

#include <stdbool.h>
#include <stdint.h>

static const char *shell_command_argument(const char *command,
                                         const char *prefix)
{
    while (*prefix != '\0' && *command == *prefix) {
        command++;
        prefix++;
    }

    return *prefix == '\0' ? command : 0;
}

static void batch_execute_line(const char *line)
{
    if (line[0] == '\0')
        return;

    if (shell_command_argument(line, "echo") != 0 &&
        (line[4] == '\0' || line[4] == ' ')) {
        printf_("%s\n", line[4] == '\0' ? "" : line + 5);
        return;
    }

    const char *path = shell_command_argument(line, "exec ");
    if (path != 0) {
        while (*path == ' ')
            path++;

        if (*path == '\0') {
            printf_("Usage: exec <file.exe>\n");
        } else {
            int exit_status;
            if (elf_exec_file(path, &exit_status) == 0)
                printf_("Program exited with status %d.\n", exit_status);
        }
        return;
    }

    if (line[0] == 'e' && line[1] == 'x' &&
        line[2] == 'e' && line[3] == 'c' &&
        line[4] == '\0') {
        printf_("Usage: exec <file.exe>\n");
        return;
    }

    printf_("Unknown batch command: %s\n", line);
}

static void batch_finish_line(char *line, uint32_t *count, bool *too_long)
{
    if (*too_long) {
        printf_("Batch line is too long.\n");
    } else {
        line[*count] = '\0';
        batch_execute_line(line);
    }

    *count = 0;
    *too_long = false;
}

void run_batch(const char *path)
{
    DISK *disk = storage_get_disk();

    if (!disk) {
        printf_("Storage is not mounted\n");
        return;
    }

    FAT_File *file = FAT_Open(disk, path);

    if (!file || file->IsDirectory) {
        if (file) {
            printf_("%s is a directory.\n", path);
            FAT_Close(file);
        } else {
            printf_("Batch file could not be opened.\n");
        }
        return;
    }

    char line[128];
    uint32_t count = 0;
    bool too_long = false;
    uint8_t c;

    while (FAT_Read(disk, file, 1, &c) == 1) {
        if (c == '\r')
            continue;

        if (c == '\n') {
            batch_finish_line(line, &count, &too_long);
        } else if (!too_long && count < sizeof(line) - 1) {
            line[count++] = (char)c;
        } else {
            too_long = true;
        }
    }

    if (count > 0 || too_long)
        batch_finish_line(line, &count, &too_long);

    FAT_Close(file);
}