#pragma once

#include "stdbool.h"
#include "drivers/keyboard.h"

#define VIDEO_COLUMNS 80
#define VIDEO_ROWS 25
#define VIDEO_MEMORY ((volatile uint16_t *)0xB8000)
#define VIDEO_ATTRIBUTE 0x0F00
#define VIDEO_CURSOR_COMMAND 0x3D4
#define VIDEO_CURSOR_DATA 0x3D5
#define NEWLINE "\n"
#define VIDEO_DEFAULT_FOREGROUND 0x0F
#define BLACK    0x000000
#define RED      0xAA0000
#define GREEN    0x00AA00
#define YELLOW   0xAA5500
#define BLUE     0x0000AA
#define MAGENTA  0xAA00AA
#define CYAN     0x00AAAA
#define WHITE    0xAAAAAA

#define BRIGHT_BLACK   0x555555
#define BRIGHT_RED     0xFF5555
#define BRIGHT_GREEN   0x55FF55
#define BRIGHT_YELLOW  0xFFFF55
#define BRIGHT_BLUE    0x5555FF
#define BRIGHT_MAGENTA 0xFF55FF
#define BRIGHT_CYAN    0x55FFFF
#define BRIGHT_WHITE   0xFFFFFF

#define ANSI_BLACK    "\033[30m"
#define ANSI_RED      "\033[31m"
#define ANSI_GREEN    "\033[32m"
#define ANSI_YELLOW   "\033[33m"
#define ANSI_BLUE     "\033[34m"
#define ANSI_MAGENTA  "\033[35m"
#define ANSI_CYAN     "\033[36m"
#define ANSI_WHITE    "\033[37m"
#define ANSI_RESET    "\033[0m"
#define ANSI_256_COLOR(index) "\033[38;5;" #index "m"
#define ANSI_RGB(red, green, blue) "\033[38;2;" #red ";" #green ";" #blue "m"

#define RESET ANSI_RESET
//Lang CODE
#define EN_US_KEY_CODE_A 0x1E
#define EN_US_KEY_CODE_B 0x30
#define EN_US_KEY_CODE_C 0x2E
#define EN_US_KEY_CODE_D 0x20
#define EN_US_KEY_CODE_E 0x12
#define EN_US_KEY_CODE_F 0x21
#define EN_US_KEY_CODE_G 0x22
#define EN_US_KEY_CODE_H 0x23
#define EN_US_KEY_CODE_I 0x17
#define EN_US_KEY_CODE_J 0x24
#define EN_US_KEY_CODE_K 0x25
#define EN_US_KEY_CODE_L 0x26
#define EN_US_KEY_CODE_M 0x32
#define EN_US_KEY_CODE_N 0x31
#define EN_US_KEY_CODE_O 0x18
#define EN_US_KEY_CODE_P 0x19
#define EN_US_KEY_CODE_Q 0x10
#define EN_US_KEY_CODE_R 0x13
#define EN_US_KEY_CODE_S 0x1F
#define EN_US_KEY_CODE_T 0x14
#define EN_US_KEY_CODE_U 0x16
#define EN_US_KEY_CODE_V 0x2F
#define EN_US_KEY_CODE_W 0x11
#define EN_US_KEY_CODE_X 0x2D
#define EN_US_KEY_CODE_Y 0x15
#define EN_US_KEY_CODE_Z 0x2C
#define KEY_CODE_1 0x02
#define KEY_CODE_2 0x03
#define KEY_CODE_3 0x04
#define KEY_CODE_4 0x05
#define KEY_CODE_5 0x06
#define KEY_CODE_6 0x07
#define KEY_CODE_7 0x08
#define KEY_CODE_8 0x09
#define KEY_CODE_9 0x0A
#define KEY_CODE_0 0x0B
#define EN_US_KEY_CODE_MINUS 0x0C
#define EN_US_KEY_CODE_EQUALS 0x0D
#define EN_US_KEY_CODE_L_BRACKET 0x1A
#define EN_US_KEY_CODE_R_BRACKET 0x1B
#define EN_US_KEY_CODE_SEMICOLON 0x27
#define EN_US_KEY_CODE_APOSTROPHE 0x28
#define EN_US_KEY_CODE_GRAVE 0x29
#define EN_US_KEY_CODE_BACKSLASH 0x2B
#define EN_US_KEY_CODE_COMMA 0x33
#define EN_US_KEY_CODE_PERIOD 0x34
#define EN_US_KEY_CODE_SLASH 0x35
//still CODE
#define KEY_CODE_SPACE 0x39
#define KEY_CODE_ENTER 0x1C
#define KEY_CODE_DELETE 0x0E
#define KEY_CODE_L_SHIFT 0x2A
#define KEY_CODE_R_SHIFT 0x36

void console_update_cursor(void);

void console_scroll(void);

void console_clear(void);

uint16_t console_attribute(void);

void console_reset_color(void);

void console_apply_ansi(void);

void putchar_(char character);

int getchar(void);
void console_input_push(char character);

char en_us_read_character(struct KeyboardEvent event);

void en_us_handle_input(struct KeyboardEvent event);

void test_handle_input(struct KeyboardEvent event);

void halt(void);

void cli(void);