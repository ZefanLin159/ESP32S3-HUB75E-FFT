#pragma once

#include <stdint.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef uint16_t ui_color_t;

static inline ui_color_t ui_rgb(uint8_t r, uint8_t g, uint8_t b)
{
    return (uint16_t)(((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3));
}

void ui_clear(uint16_t *fb, int width, int height, ui_color_t color);

void ui_draw_pixel(uint16_t *fb, int width, int height, int x, int y, ui_color_t color);

void ui_draw_rect(uint16_t *fb, int width, int height,
                  int x, int y, int w, int h, ui_color_t color);

ui_color_t ui_hsv_to_rgb565(float h, float s, float v);

void ui_draw_spectrum_bars(uint16_t *fb, int width, int height,
                           const float *bins, int bin_count);

#ifdef __cplusplus
}
#endif
