
#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>

#include "custom/boot.h"
#include "custom/logo.h"
#include "drivers/framebuffer.h"
#include "custom/text.h"
#include "x86_64/rtc.h"

#define BOOT_BACKGROUND 0x101827
#define BOOT_BAR        BRIGHT_YELLOW
#define BOOT_TEXT       BRIGHT_WHITE
#define BOOT_MUTED      0xAAB4C3
#define BOOT_TRACK      0x29364A
#define BOOT_GLOW       0xFFFFFF

#define GLOW_WIDTH      100
#define GLOW_CENTER     50
#define ANIMATION_STEP  4

#define LOGO_FRAME_DELAY 3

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

static uint32_t animation_x;
static bool animation_forward = true;

static uint8_t boot_progress;

static uint32_t logo_frame = 0;
static uint32_t logo_frame_counter = 0;

/* Forward declarations */
static void loading_bar(uint8_t progress);
static void draw_loading_bar(uint8_t progress);
static void loading_bar(uint8_t progress);
static void draw_loading_bar(uint8_t progress);
static void animate_logo(void);
static void draw_logo(uint32_t frame);

/* -------------------------------------------------
   Rectangle drawing
------------------------------------------------- */

static void fill_rect(uint32_t x, uint32_t y,
                      uint32_t width, uint32_t height,
                      uint32_t color)
{
    for (uint32_t row = 0; row < height; row++) {
        for (uint32_t column = 0; column < width; column++) {
            framebuffer_set_pixel(
                x + column,
                y + row,
                color
            );
        }
    }
}

/* -------------------------------------------------
   RGB color blending
------------------------------------------------- */

static uint32_t blend_color(uint32_t color1,
                            uint32_t color2,
                            uint8_t amount)
{
    uint32_t r1 = (color1 >> 16) & 0xFF;
    uint32_t g1 = (color1 >> 8) & 0xFF;
    uint32_t b1 = color1 & 0xFF;

    uint32_t r2 = (color2 >> 16) & 0xFF;
    uint32_t g2 = (color2 >> 8) & 0xFF;
    uint32_t b2 = color2 & 0xFF;

    uint32_t r =
        (r1 * (255 - amount) + r2 * amount) / 255;

    uint32_t g =
        (g1 * (255 - amount) + g2 * amount) / 255;

    uint32_t b =
        (b1 * (255 - amount) + b2 * amount) / 255;

    return (r << 16) | (g << 8) | b;
}

/* -------------------------------------------------
   Gradient glow
------------------------------------------------- */

static void draw_glow(uint32_t x, uint32_t y)
{
    uint32_t inner_width = bar_width - 4;
    uint32_t inner_height = bar_height - 4;

    for (uint32_t i = 0; i < GLOW_WIDTH; i++) {

        uint32_t distance =
            i <= GLOW_CENTER
                ? i
                : GLOW_WIDTH - 1 - i;

        uint32_t intensity =
            distance * 255 / GLOW_CENTER;

        if (intensity > 255) {
            intensity = 255;
        }

        uint32_t color = blend_color(
            BOOT_BAR,
            BOOT_GLOW,
            (uint8_t)intensity
        );

        int64_t pixel_x = (int64_t)x + i;

        if (pixel_x < (int64_t)bar_x + 2 ||
            pixel_x >= (int64_t)bar_x + 2 + inner_width) {
            continue;
        }

        fill_rect(
            (uint32_t)pixel_x,
            y,
            1,
            inner_height,
            color
        );
    }
}

/* -------------------------------------------------
   Loading bar rendering
------------------------------------------------- */

static void draw_loading_bar(uint8_t progress)
{
    uint32_t inner_width = bar_width - 4;
    uint32_t inner_height = bar_height - 4;

    fill_rect(
        bar_x + 2,
        bar_y + 2,
        inner_width,
        inner_height,
        BOOT_TRACK
    );

    uint32_t filled_width =
        (uint32_t)((uint64_t)inner_width * progress / 100);

    fill_rect(
        bar_x + 2,
        bar_y + 2,
        filled_width,
        inner_height,
        BOOT_BAR
    );
}

/* -------------------------------------------------
   Animation update
------------------------------------------------- */

static void loading_bar(uint8_t progress)
{
    uint32_t inner_width = bar_width - 4;

    if (inner_width <= GLOW_WIDTH) {
        draw_loading_bar(progress);
        return;
    }

    uint32_t max_x = inner_width - GLOW_WIDTH;

    if (animation_forward) {

        if (animation_x + ANIMATION_STEP >= max_x) {
            animation_x = max_x;
            animation_forward = false;
        } else {
            animation_x += ANIMATION_STEP;
        }

    } else {

        if (animation_x <= ANIMATION_STEP) {
            animation_x = 0;
            animation_forward = true;
        } else {
            animation_x -= ANIMATION_STEP;
        }
    }

    draw_loading_bar(progress);

    draw_glow(
        bar_x + 2 + animation_x,
        bar_y + 2
    );
}

/* -------------------------------------------------
   Public animation tick
------------------------------------------------- */

void boot_screen_tick(void)
{
    if (!boot_screen_ready) {
        return;
    }

    loading_bar(boot_progress);
    animate_logo();
}

/* -------------------------------------------------
   RTC wait
------------------------------------------------- */

void boot_screen_wait_one_second(void)
{
    uint8_t second = rtc_seconds();
    uint32_t frame_counter = 0;

    while (rtc_seconds() == second) {

        frame_counter++;

        if (frame_counter >= 1000) {
            boot_screen_tick();
            frame_counter = 0;
        }

        __asm__ volatile ("pause");
    }
}

/* -------------------------------------------------
   Centered text
------------------------------------------------- */

static void draw_centered_text(uint32_t y,
                               const char *text,
                               uint32_t color,
                               uint32_t scale)
{
    size_t length = 0;

    while (text[length] != '\0') {
        length++;
    }

    uint32_t glyph_width = 8u * scale;

    uint64_t text_width =
        (uint64_t)length * glyph_width;

    uint32_t x =
        text_width < screen_width
            ? (screen_width - (uint32_t)text_width) / 2
            : 0;

    while (*text != '\0' &&
           x <= screen_width &&
           glyph_width <= screen_width - x) {

        framebuffer_draw_char(
            x,
            y,
            *text,
            color,
            scale
        );

        x += glyph_width;
        text++;
    }
}

/* -------------------------------------------------
   Logo
------------------------------------------------- */


static void animate_logo(void)
{
    logo_frame_counter++;

    if (logo_frame_counter >= LOGO_FRAME_DELAY) {

        logo_frame_counter = 0;

        logo_frame++;

        if (logo_frame >= IMAGE_FRAMES) {
            logo_frame = 0;
        }

        draw_logo(logo_frame);
    }
}

static void draw_logo(uint32_t frame)
{
    if (frame >= IMAGE_FRAMES)
        frame = 0;

    for (uint32_t y = 0; y < logo_size; y++) {

        uint32_t source_y =
            (uint32_t)((uint64_t)y * IMAGE_HEIGHT / logo_size);

        for (uint32_t x = 0; x < logo_size; x++) {

            uint32_t source_x =
                (uint32_t)((uint64_t)x * IMAGE_WIDTH / logo_size);

            uint32_t color =
                ((uint32_t)logo_bitmap[frame][source_y][source_x][0] << 16) |
                ((uint32_t)logo_bitmap[frame][source_y][source_x][1] << 8) |
                (uint32_t)logo_bitmap[frame][source_y][source_x][2];

            framebuffer_set_pixel(
                logo_x + x,
                logo_y + y,
                color
            );
        }
    }
}


/* -------------------------------------------------
   Initialization
------------------------------------------------- */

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

    logo_y =
        screen_height > content_height
            ? (screen_height - content_height) / 2
            : 0;

    status_y = logo_y + logo_size + 42;

    bar_y = status_y + 28;

    bar_width = screen_width * 3 / 4;

    if (bar_width > 720) {
        bar_width = 720;
    }

    bar_x = (screen_width - bar_width) / 2;

    animation_x = 0;
    animation_forward = true;
    boot_progress = 0;

    framebuffer_clear(BOOT_BACKGROUND);

    logo_frame = 0;
    logo_frame_counter = 0;

    draw_logo(logo_frame);

    draw_centered_text(
        logo_y + logo_size + 10,
        "ORANGE TEA OS",
        BOOT_TEXT,
        3
    );

    boot_screen_ready = true;

    boot_screen_update(0, "Starting kernel...");

    return true;
}

/* -------------------------------------------------
   Boot screen update
------------------------------------------------- */

void boot_screen_update(uint8_t progress,
                        const char *status)
{
    if (!boot_screen_ready) {
        return;
    }

    if (progress > 100) {
        progress = 100;
    }

    boot_progress = progress;

    fill_rect(
        0,
        status_y,
        screen_width,
        16,
        BOOT_BACKGROUND
    );

    draw_centered_text(
        status_y,
        status,
        BOOT_MUTED,
        1
    );

    /* Border */

    fill_rect(bar_x, bar_y, bar_width, 1, BOOT_BAR);

    fill_rect(
        bar_x,
        bar_y + bar_height - 1,
        bar_width,
        1,
        BOOT_BAR
    );

    fill_rect(bar_x, bar_y, 1, bar_height, BOOT_BAR);

    fill_rect(
        bar_x + bar_width - 1,
        bar_y,
        1,
        bar_height,
        BOOT_BAR
    );

    /* Draw current loading state */

    draw_loading_bar(boot_progress);

    boot_screen_tick();
}
