// #include "userland/shell/shell.h"
// #include "custom/text.h"
// #include "drivers/printf.h"
// #include "exec/execute.h"
// #include "fat/fat.h"
// #include "fat/storage.h"
// #include "userland/shell/batch.h"

// #include <stdint.h>

// #define SHELL_PROMPT "Shell$ "
// #define SHELL_INPUT_SIZE 64

// static int shell_command_equals(const char *command, const char *expected)
// {
//     while (*command && *command == *expected) {
//         command++;
//         expected++;
//     }

//     return *command == '\0' && *expected == '\0';
// }

// static const char *shell_command_argument(const char *command,
//                                          const char *prefix)
// {
//     while (*prefix != '\0' && *command == *prefix) {
//         command++;
//         prefix++;
//     }

//     return *prefix == '\0' ? command : 0;
// }

// static void shell_print_short_name(const FAT_DirectoryEntry *entry)
// {
//     char name[13];
//     size_t position = 0;
//     size_t base_length = 8;
//     size_t extension_length = 3;

//     while (base_length > 0 && entry->Name[base_length - 1] == ' ') {
//         base_length--;
//     }
//     while (extension_length > 0 &&
//            entry->Name[8 + extension_length - 1] == ' ') {
//         extension_length--;
//     }

//     for (size_t i = 0; i < base_length; i++) {
//         name[position++] = (char)entry->Name[i];
//     }
//     if (extension_length > 0) {
//         name[position++] = '.';
//         for (size_t i = 0; i < extension_length; i++) {
//             name[position++] = (char)entry->Name[8 + i];
//         }
//     }
//     name[position] = '\0';
//     printf_("%s", name);
// }

// static void shell_list_directory(const char *path)
// {
//     DISK *disk = storage_get_disk();
//     if (disk == 0) {
//         printf_("Storage is not mounted.\n");
//         return;
//     }

//     FAT_File *directory = FAT_Open(disk, path);
//     if (directory == 0) {
//         return;
//     }
//     if (!directory->IsDirectory) {
//         printf_("%s is not a directory.\n", path);
//         FAT_Close(directory);
//         return;
//     }

//     FAT_DirectoryEntry entry;
//     while (FAT_ReadEntry(disk, directory, &entry)) {
//         if (entry.Name[0] == 0) {
//             break;
//         }
//         if (entry.Name[0] == 0xE5 ||
//             entry.Attributes == FAT_ATTRIBUTE_LFN ||
//             (entry.Attributes & FAT_ATTRIBUTE_VOLUME_ID) != 0) {
//             continue;
//         }

//         shell_print_short_name(&entry);
//         if ((entry.Attributes & FAT_ATTRIBUTE_DIRECTORY) != 0) {
//             printf_("  <DIR>\n");
//         } else {
//             printf_("  %u bytes\n", (unsigned int)entry.Size);
//         }
//     }
//     FAT_Close(directory);
// }

// static void shell_print_file(const char *path)
// {
//     uint8_t buffer[128];

//     DISK *disk = storage_get_disk();
//     if (disk == 0) {
//         printf_("Storage is not mounted.\n");
//         return;
//     }

//     FAT_File *file = FAT_Open(disk, path);
//     if (file == 0) {
//         return;
//     }
//     if (file->IsDirectory) {
//         printf_("%s is a directory.\n", path);
//         FAT_Close(file);
//         return;
//     }

//     uint32_t bytes_read;
//     while ((bytes_read = FAT_Read(disk, file, sizeof(buffer), buffer)) != 0) {
//         for (uint32_t i = 0; i < bytes_read; i++) {
//             printf_("%c", (char)buffer[i]);
//         }
//     }
//     FAT_Close(file);
//     printf_("\n");
// }

// static void shell_handle_keyboard(struct KeyboardEvent event)
// {
//     if (event.type == KEYBOARD_EVENT_TYPE_MAKE &&
//         event.code == KEY_CODE_ENTER) {
//         console_input_push('\n');
//         printf_(NEWLINE);
//     } else if (event.type == KEYBOARD_EVENT_TYPE_MAKE &&
//                event.code == KEY_CODE_DELETE) {
//         console_input_push('\b');
//     } else {
//         en_us_handle_input(event);
//     }
// }

// void shell_loop(void)
// {
//     keyboard_set_handler(shell_handle_keyboard);
//     printf_("Files on storage:\n");
//     shell_list_directory("/");
//     printf_(ANSI_BLUE SHELL_PROMPT ANSI_RESET);

//     for (;;) {
//         char command[SHELL_INPUT_SIZE];

//         if (!string_read_line(command, sizeof(command))) {
//             printf_("Command is too long.\n");
//         } else if (command[0] != '\0') {
//             if (shell_command_equals(command, "help")) {
//                 printf_("===============\n");
//                 printf_("help\n");
//                 printf_("fastfetch\n");
//                 printf_("echo\n");
//                 printf_("hello\n");
//                 printf_("ls [path]\n");
//                 printf_("cat <file>\n");
//                 printf_("edit <file>\n");
//                 printf_("run <file>\n");
//                 printf_("exec <file.exe>\n");
//                 printf_("===============\n");
//             }
//             else if (shell_command_equals(command, "fastfetch")) {

                    
//                         const char *logo[] = {
//                             "          ####",
//                             "          ##@@##",
//                             "          ##@@@@##",
//                             "          ##@@**@@##",
//                             "            ##@@@@*@##",
//                             "              ##@@@@##    ##########",
//                             "            ######@@##  ##@@@@@@@@@@##",
//                             "        ####::::::######@@@@@@@@####",
//                             "      ##::::    ::##############",
//                             "    ##::::  ::::::::##::##",
//                             "    ##::  ::::::::::::::::##",
//                             "    ##::  ::::::::::::::::##",
//                             "    ##::::::::::::::::::::##",
//                             "    ##::::::::::::::::::::##",
//                             "      ##::::::::::::::::##",
//                             "        ##::::::::::::##",
//                             "          ############"
//                         }; 
                        
                        
//                         int rows = sizeof(logo) / sizeof(logo[0]);

//                         for (int i = 0; i < rows; i++)
//                         {
//                             printf_(ANSI_256_COLOR(208) "%s\n" RESET, logo[i]);
//                         }
//                             printf_(ANSI_256_COLOR(208) "Welcome to Orangetea OS\n" RESET);

//             }
//             else if (shell_command_equals(command, "cls")) {
//                 console_clear();
//             }
//             else if (shell_command_equals(command, "panic")) {
//                 cli();
//             }
//             else if (shell_command_equals (command, "echo"))
//             {
//                 printf_(NEWLINE);
//             }
//             else if (command[0]== 'e' && command[1]== 'c' && command[2]== 'h' && command[3]== 'o' && command[4]== ' ') {
//                 printf_("%s\n", command + 5);
//             }
//             else if (shell_command_equals(command, "hello")) {
//                 printf_("Hello, USER!!\n");
//             }
//             else if (shell_command_equals(command, "ls")) {
//                 shell_list_directory("/");
//             }
//             else if (shell_command_argument(command, "ls ") != 0) {
//                 const char *path = shell_command_argument(command, "ls ");
//                 while (*path == ' ') {
//                     path++;
//                 }
//                 shell_list_directory(*path == '\0' ? "/" : path);
//             }
//             else if (shell_command_argument(command, "cat ") != 0) {
//                 const char *path = shell_command_argument(command, "cat ");
//                 while (*path == ' ') {
//                     path++;
//                 }
//                 if (*path == '\0') {
//                     printf_("Usage: cat <file>\n");
//                 } else {
//                     shell_print_file(path);
//                 }
//             }
//             else if (shell_command_equals(command, "calc")) {
//                 printf_("use calc for\n use +-*/\n");
//             }
//             else if (command[0] == 'c' && command[1] == 'a' && command[2] == 'l' && command[3] == 'c' && command[4] == ' ') {
//                 printf_("test\n");
//             }
//             /*else if (shell_command_equals(command, "readDisk")) {
//                 readDisk();
//             }*/
//             else if (shell_command_argument(command, "edit ") != 0) {
//                 const char *path = shell_command_argument(command, "edit ");
//                 while (*path == ' ') {
//                     path++;
//                 }
//                 if (*path == '\0') {
//                     printf_("Usage: edit <file>\n");
//                 } else {
//                     shell_print_file(path);
//                 }
//             }
//             else if (shell_command_equals(command, "asmexe")) {
//                 printf_(ANSI_GREEN "to use Assembly x86_64 sysntax to execute" ANSI_RESET NEWLINE);
//                 printf_(ANSI_RED "Can break computer if wrong syntax executed" ANSI_RESET NEWLINE);
//             }
//             else if (command[0] == 'a' && command[1] == 's' && command[2] == 'm' && command[3] == 'e' && command[4] == 'x' && command[5] == 'e' && command[6] == ' ') {
//                 /*__asm__ volatile ("just wan to see");*/
//                 printf_(ANSI_YELLOW "not supported yet" ANSI_RESET NEWLINE);
//             }
//             else if (shell_command_equals(command, "exec")) {
//                 printf_("Usage: exec <file.exe>\n");
//             }
//             else if (shell_command_argument(command, "exec ") != 0) {
//                 const char *path = shell_command_argument(command, "exec ");
//                 while (*path == ' ')
//                     path++;

//                 if (*path == '\0') {
//                     printf_("Usage: exec <file.exe>\n");
//                 } else {
//                     int exit_status;
//                     if (elf_exec_file(path, &exit_status) == 0)
//                         printf_(ANSI_GREEN"Program exited with status %d."RESET NEWLINE, exit_status);
//                 }
//             }
//             /*else if (shell_command_equals(command, "Dump")) {
//                 hexDump();
//             }*/
//            else if (shell_command_argument(command, "run ") != 0) {
//                 const char *path = shell_command_argument(command, "run ");

//                     while (*path == ' ')
//                         path++;

//                     if (*path == '\0')
//                         printf_("Usage: run <file>\n");
//                     else
//                         run_batch(path);
//             }
//             else if (shell_command_equals(command, "panic")) {
//                 cli();
//             }
//             else {
//                 printf_("Unknown command. Try 'help'.\n");
//             }
//         }

//         printf_(ANSI_BLUE SHELL_PROMPT ANSI_RESET);
//     }
// }

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/wait.h>
#include <errno.h>

char sh_prompt_user[32] = "root";
const char *sh_prompt_os = "-ortos$ ";

#define SH_INITIAL_LINE_SIZE 128
#define SH_TOK_BUFSIZE 64
#define SH_TOK_DELIM " \t\r\n\a"

static char *shell_read_line(void)
{
    size_t capacity = SH_INITIAL_LINE_SIZE;
    size_t length = 0;
    char *buffer = malloc(capacity);
    int ch;

    if (buffer == NULL) {
        perror("shell: malloc");
        return NULL;
    }

    for (;;) {
        ch = getchar();

        if (ch == EOF) {
            if (length == 0) {
                free(buffer);
                return NULL;
            }
            break;
        }

        if (ch == '\r')
            continue;

        if (ch == '\n')
            break;

        /* Support both common terminal erase characters. */
        if (ch == '\b' || ch == 0x7f) {
            if (length > 0) {
                --length;
                printf("\b \b");
                fflush(stdout);
            }
            continue;
        }

        if (length + 1 >= capacity) {
            size_t new_capacity = capacity * 2;
            char *new_buffer = realloc(buffer, new_capacity);
            if (new_buffer == NULL) {
                free(buffer);
                perror("shell: realloc");
                return NULL;
            }
            buffer = new_buffer;
            capacity = new_capacity;
        }

        buffer[length++] = (char)ch;
    }

    buffer[length] = '\0';
    return buffer;
}

static char **sh_split_line(char *line)
{
    size_t capacity = SH_TOK_BUFSIZE;
    size_t count = 0;
    char **tokens = malloc(capacity * sizeof(*tokens));
    char *token;

    if (tokens == NULL) {
        perror("shell: malloc");
        return NULL;
    }

    token = strtok(line, SH_TOK_DELIM);
    while (token != NULL) {
        if (count + 1 >= capacity) {
            size_t new_capacity = capacity + SH_TOK_BUFSIZE;
            char **new_tokens = realloc(tokens,
                                        new_capacity * sizeof(*tokens));
            if (new_tokens == NULL) {
                free(tokens);
                perror("shell: realloc");
                return NULL;
            }
            tokens = new_tokens;
            capacity = new_capacity;
        }

        tokens[count++] = token;
        token = strtok(NULL, SH_TOK_DELIM);
    }

    tokens[count] = NULL;
    return tokens;
}

static int sh_launch(char **args)
{
    pid_t pid = fork();

    if (pid == 0) {
        execvp(args[0], args);
        fprintf(stderr, "%s: command not found or could not be executed: %s\n",
                args[0], strerror(errno));
        _exit(127);
    }

    if (pid < 0) {
        perror("shell: fork");
        return 1;
    }

    for (;;) {
        int status;
        pid_t result = waitpid(pid, &status, WUNTRACED);

        if (result < 0) {
            if (errno == EINTR)
                continue;
            perror("shell: waitpid");
            break;
        }

        if (WIFEXITED(status) || WIFSIGNALED(status) || WIFSTOPPED(status))
            break;
    }

    return 1;
}

static void sh_print_help(void)
{
    puts("Orange Tea OS shell");
    puts("Built-in commands:");
    puts("  help             Show this help");
    puts("  fastfetch        Show Orange Tea OS logo");
    puts("  cls              Clear the terminal");
    puts("  echo [text...]   Print text");
    puts("  hello            Print a greeting");
    puts("  calc             Show calculator status");
    puts("  asmexe           Show assembly execution status");
    puts("  panic            Show why the old kernel panic command is unavailable");
    puts("  usermod          Run the following command to rename the user and update their home directory");
    puts("  exit             Exit the shell");
    puts("");
    puts("External commands (if installed):");
    puts("  ls [path]        List directory contents");
    puts("  cat <file>       Print a file");
    puts("  edit <file>      Launch the editor");
    puts("  run <file>       Launch the batch/script runner");
    puts("  exec <file>      Execute a program");
}

static void sh_fastfetch(void)
{
    static const char *logo[] = {
        "          ####",
        "          ##@@##",
        "          ##@@@@##",
        "          ##@@**@@##",
        "            ##@@@@*@##",
        "              ##@@@@##    ##########",
        "            ######@@##  ##@@@@@@@@@@##",
        "        ####::::::######@@@@@@@@####",
        "      ##::::    ::##############",
        "    ##::::  ::::::::##::##",
        "    ##::  ::::::::::::::::##",
        "    ##::  ::::::::::::::::##",
        "    ##::::::::::::::::::::##",
        "    ##::::::::::::::::::::##",
        "      ##::::::::::::::::##",
        "        ##::::::::::::##",
        "          ############"
    };
    size_t i;


    for (i = 0; i < sizeof(logo) / sizeof(logo[0]); ++i)
        printf("\033[38;5;208m%s\033[0m\n", logo[i]);

    printf("\033[38;5;208mWelcome to Orange Tea OS\033[0m\n");
}

static int sh_echo(char **args)
{
    int i;

    for (i = 1; args[i] != NULL; ++i) {
        if (i > 1)
            putchar(' ');
        fputs(args[i], stdout);
    }
    putchar('\n');
    return 1;
}

static int sh_exit(char **args)
{
    (void)args;
    return 0;
}

static int sh_usermod(char **args) {
    if (args[1] == NULL) {
        fprintf(stderr, "Usage: usermod <new_username>\n");
        printf("Current user: %s\n", sh_prompt_user);
        return 1;
    }

    if (strlen(args[1]) >= sizeof(sh_prompt_user)) {
        printf("Username is too long!\n");
        return 1;
    }

    snprintf(sh_prompt_user, sizeof(sh_prompt_user), "%s", args[1]);

    printf("Username changed to %s\n", sh_prompt_user);
    return 1;
}

static int sh_execute(char **args)
{
    char *command = args[0];

    if (command == NULL)
        return 1;

    if (strcmp(command, "help") == 0) {
        sh_print_help();
        return 1;
    }

    if (strcmp(command, "fastfetch") == 0) {
        sh_fastfetch();
        return 1;
    }

    if (strcmp(command, "cls") == 0) {
        fputs("\033[2J\033[H", stdout);
        fflush(stdout);
        return 1;
    }

    if (strcmp(command, "echo") == 0)
        return sh_echo(args);

    if (strcmp(command, "hello") == 0) {
        printf("Hello, %s!!\n", sh_prompt_user);
        return 1;
    }

    if (strcmp(command, "calc") == 0) {
        puts("Calculator is not implemented yet.");
        puts("Supported operators planned: + - * /");
        return 1;
    }

    if (strcmp(command, "asmexe") == 0) {
        puts("x86_64 assembly execution is not supported by this shell yet.");
        return 1;
    }

    if (strcmp(command, "panic") == 0) {
        puts("The old panic command invoked a kernel-only CLI function.");
        puts("It is disabled in userspace to avoid crashing the operating system.");
        return 1;
    }

    if (strcmp(command, "usermod") == 0 ) {
        return sh_usermod(args);
    }

    if (strcmp(command, "exit") == 0)
        return sh_exit(args);

    /*
     * These commands are delegated to userspace programs. This avoids
     * calling kernel-private FAT/ELF/batch functions from a musl process.
     * Their corresponding executables must exist in PATH (or use a path).
     */
    if (strcmp(command, "ls") == 0 ||
        strcmp(command, "cat") == 0 ||
        strcmp(command, "edit") == 0 ||
        strcmp(command, "run") == 0 ||
        strcmp(command, "exec") == 0) {
        if ((strcmp(command, "cat") == 0 ||
             strcmp(command, "edit") == 0 ||
             strcmp(command, "run") == 0 ||
             strcmp(command, "exec") == 0) && args[1] == NULL) {
            fprintf(stderr, "Usage: %s <file>\n", command);
            return 1;
        }
        return sh_launch(args);
    }

    return sh_launch(args);
}

void shell_loop(void)
{
    int running = 1;

    while (running) {
       
        printf("%s%s", sh_prompt_user, sh_prompt_os);
        fflush(stdout);

        char *line = shell_read_line();
        char **args;

        if (line == NULL)
            break;

        args = sh_split_line(line);
        if (args == NULL) {
            free(line);
            continue;
        }

        running = sh_execute(args);
        fflush(stdout);

        free(args);
        free(line);
    }
}

int main(int argc, char **argv)
{
    (void)argc;
    (void)argv;

    shell_loop();
    return 0;
}
