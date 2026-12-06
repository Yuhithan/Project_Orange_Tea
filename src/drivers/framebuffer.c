#include "drivers/framebuffer.h"
#include "custom/font.h"
#include "core/type.h"

uint32_t framebuffer_foreground = 0xFFFFFF;

static volatile uint32_t *framebuffer_address;
static uint32_t framebuffer_pitch_pixels;
static uint32_t framebuffer_width_pixels;
static uint32_t framebuffer_height_pixels;
static uint8_t framebuffer_bpp;

bool framebuffer_init(uint64_t address, uint32_t pitch,
                      uint32_t width, uint32_t height,
                      uint8_t bits_per_pixel)
{
    if (address == 0 || width == 0 || height == 0 ||
        (bits_per_pixel != 24 && bits_per_pixel != 32)) {
        framebuffer_address = NULL;
        return false;
    }

    framebuffer_address = (volatile uint32_t *)(uintptr_t)address;
    framebuffer_width_pixels = width;
    framebuffer_height_pixels = height;
    framebuffer_bpp = bits_per_pixel;
    framebuffer_pitch_pixels = pitch / (bits_per_pixel / 8);
    return true;
}

bool framebuffer_is_ready(void)
{
    return framebuffer_address != NULL;
}

uint32_t framebuffer_width(void)
{
    return framebuffer_width_pixels;
}

uint32_t framebuffer_height(void)
{
    return framebuffer_height_pixels;
}

void framebuffer_color(uint32_t color) {
    if (framebuffer_address == NULL)
    {
        return;
    }

    for (uint32_t y; y < framebuffer_height_pixels; y++) {
        for (uint32_t x; x < framebuffer_width_pixels; x++) {
            framebuffer_set_pixel(y,x,color);
        }
    }

}

void framebuffer_set_pixel(uint32_t x, uint32_t y, uint32_t color)
{
    if (framebuffer_address == NULL ||
        x >= framebuffer_width_pixels ||
        y >= framebuffer_height_pixels) {
        return;
    }

    framebuffer_address[y * framebuffer_pitch_pixels + x] = color;
}

void framebuffer_clear_pixel(uint32_t x, uint32_t y, uint32_t color)
{
    if (framebuffer_address == NULL ||
        x >= framebuffer_width_pixels ||
        y >= framebuffer_height_pixels) {
        return;
    }

    framebuffer_address[y * framebuffer_pitch_pixels + x] = color;
}

void framebuffer_clear(uint32_t color)
{
    if (framebuffer_address == NULL) {
        return;
    }

    for (uint32_t y = 0; y < framebuffer_height_pixels; y++) {
        for (uint32_t x = 0; x < framebuffer_width_pixels; x++) {
            framebuffer_address[y * framebuffer_pitch_pixels + x] = color;
        }
    }
}

void framebuffer_draw_char(uint32_t x, uint32_t y,
                          char character, uint32_t color,
                          uint32_t scale)
{
    if (scale == 0)
        return;

    uint8_t glyph = (uint8_t)character;

    for (uint32_t row = 0; row < 16; row++)
    {
        uint8_t bits = font_bitmap[glyph][row];

        for (uint32_t column = 0; column < 8; column++)
        {
            if (bits & (0x80u >> column))
            {
                for (uint32_t sy = 0; sy < scale; sy++)
                {
                    for (uint32_t sx = 0; sx < scale; sx++)
                    {
                        framebuffer_set_pixel(
                            x + column * scale + sx,
                            y + row * scale + sy,
                            color
                        );
                    }
                }
            }
        }
    }
}

void framebuffer_clear_char(uint32_t x, uint32_t y,
                          char character, uint32_t color,
                          uint32_t scale)
{
    if (framebuffer_address == NULL || scale == 0 ||
        x >= framebuffer_width_pixels ||
        y >= framebuffer_height_pixels) {
        return;
    }

    (void)character;

    uint64_t cell_width = (uint64_t)8 * scale;
    uint64_t cell_height = (uint64_t)16 * scale;
    uint32_t visible_width = framebuffer_width_pixels - x;
    uint32_t visible_height = framebuffer_height_pixels - y;

    if (cell_width > visible_width) {
        cell_width = visible_width;
    }
    if (cell_height > visible_height) {
        cell_height = visible_height;
    }

    for (uint32_t row = 0; row < cell_height; row++) {
        for (uint32_t column = 0; column < cell_width; column++) {
            framebuffer_clear_pixel(x + column, y + row, color);
        }
    }
}

void framebuffer_scroll(uint32_t rows)
{
    if (framebuffer_address == NULL || rows == 0) {
        return;
    }

    if (rows >= framebuffer_height_pixels) {
        framebuffer_clear(0x000000);
        return;
    }

    for (uint32_t y = rows; y < framebuffer_height_pixels; y++) {
        for (uint32_t x = 0; x < framebuffer_width_pixels; x++) {
            framebuffer_address[(y - rows) * framebuffer_pitch_pixels + x] =
                framebuffer_address[y * framebuffer_pitch_pixels + x];
        }
    }

    for (uint32_t y = framebuffer_height_pixels - rows;
         y < framebuffer_height_pixels; y++) {
        for (uint32_t x = 0; x < framebuffer_width_pixels; x++) {
            framebuffer_address[y * framebuffer_pitch_pixels + x] = 0x000000;
        }
    }
}
