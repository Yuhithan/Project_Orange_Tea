#include "stdio.h"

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

int main() {
    printf("hello, New Shell");
    return 0;
}

