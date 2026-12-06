#include <stddef.h>

#include "custom/boot.h"
#include "custom/logo.h"
#include "drivers/framebuffer.h"
#include "custom/text.h"

#define BOOT_BACKGROUND 0x101827
#define BOOT_BAR BRIGHT_YELLOW
#define BOOT_TEXT BRIGHT_WHITE
#define BOOT_MUTED 0xAAB4C3
#define BOOT_TRACK 0x29364A

static bool boot_screen_ready;
static uint32_t screen_width;
static uint32_t screen_height;
static uint32_t logo_size;
static uint32_t logo_x;
static uint32_t logo_y;
static uint32_t status_y;
static uint32_t bar_x;
static uint32_t bar_y;
static uint32_t bar_width;
static const uint32_t bar_height = 16;

static void fill_rect(uint32_t x, uint32_t y,
                      uint32_t width, uint32_t height,
                      uint32_t color)
{
    for (uint32_t row = 0; row < height; row++) {
        for (uint32_t column = 0; column < width; column++) {
            framebuffer_set_pixel(x + column, y + row, color);
        }
    }
}

static void draw_centered_text(uint32_t y, const char *text,
                               uint32_t color, uint32_t scale)
{
    size_t length = 0;
    while (text[length] != '\0') {
        length++;
    }

    uint32_t glyph_width = 8u * scale;
    uint64_t text_width = (uint64_t)length * glyph_width;
    uint32_t x = text_width < screen_width
                     ? (screen_width - (uint32_t)text_width) / 2
                     : 0;

    while (*text != '\0' &&
           x <= screen_width &&
           glyph_width <= screen_width - x) {
        framebuffer_draw_char(x, y, *text, color, scale);
        x += glyph_width;
        text++;
    }
}

static void draw_logo(void) {
    for (uint32_t y = 0; y < logo_size; y++) {
        uint32_t source_y = (uint32_t)((uint64_t)y * IMAGE_HEIGHT / logo_size);
        for (uint32_t x = 0; x < logo_size; x++) {
            uint32_t source_x = (uint32_t)((uint64_t)x * IMAGE_WIDTH / logo_size);
            uint32_t color =
                ((uint32_t)image_bitmap[source_y][source_x][0] << 16) |
                ((uint32_t)image_bitmap[source_y][source_x][1] << 8) |
                image_bitmap[source_y][source_x][2];

            framebuffer_set_pixel(logo_x + x, logo_y + y, color);
        }
    }
}

bool boot_screen_init(void)
{
    if (!framebuffer_is_ready()) {
        return false;
    }

    screen_width = framebuffer_width();
    screen_height = framebuffer_height();
    if (screen_width < 240 || screen_height < 180) {
        return false;
    }

    logo_size = screen_width / 3;
    if (logo_size > screen_height / 2) {
        logo_size = screen_height / 2;
    }
    if (logo_size > 360) {
        logo_size = 360;
    }

    uint32_t content_height = logo_size + 100;
    logo_x = (screen_width - logo_size) / 2;
    logo_y = screen_height > content_height
                 ? (screen_height - content_height) / 2
                 : 0;
    status_y = logo_y + logo_size + 42;
    bar_y = status_y + 28;
    bar_width = screen_width * 3 / 4;
    if (bar_width > 720) {
        bar_width = 720;
    }
    bar_x = (screen_width - bar_width) / 2;

    framebuffer_clear(BOOT_BACKGROUND);
    draw_logo();
    draw_centered_text(logo_y + logo_size + 10,
                       "ORANGE TEA os", BOOT_TEXT, 3);

    boot_screen_ready = true;
    boot_screen_update(0, "Starting kernel...");
    return true;
}

void boot_screen_update(uint8_t progress, const char *status)
{
    if (!boot_screen_ready) {
        return;
    }

    if (progress > 100) {
        progress = 100;
    }

    fill_rect(0, status_y, screen_width, 16, BOOT_BACKGROUND);
    draw_centered_text(status_y, status, BOOT_MUTED, 1);

    fill_rect(bar_x, bar_y, bar_width, 1, BOOT_BAR);
    fill_rect(bar_x, bar_y + bar_height - 1, bar_width, 1, BOOT_BAR);
    fill_rect(bar_x, bar_y, 1, bar_height, BOOT_BAR);
    fill_rect(bar_x + bar_width - 1, bar_y, 1, bar_height, BOOT_BAR);

    uint32_t inner_width = bar_width - 4;
    fill_rect(bar_x + 2, bar_y + 2, inner_width,
              bar_height - 4, BOOT_TRACK);
    uint32_t filled_width =
        (uint32_t)((uint64_t)inner_width * progress / 100);
    fill_rect(bar_x + 2, bar_y + 2, filled_width,
              bar_height - 4, BOOT_BAR);
}
