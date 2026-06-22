#include "ui_draw.h"
#include <string.h>
#include <math.h>

void ui_clear(uint16_t *fb, int width, int height, ui_color_t color)
{
    if (fb == NULL || width <= 0 || height <= 0) {
        return;
    }
    for (int i = 0; i < width * height; i++) {
        fb[i] = color;
    }
}

void ui_draw_pixel(uint16_t *fb, int width, int height, int x, int y, ui_color_t color)
{
    if (fb == NULL || x < 0 || x >= width || y < 0 || y >= height) {
        return;
    }
    fb[y * width + x] = color;
}

void ui_draw_rect(uint16_t *fb, int width, int height,
                  int x, int y, int w, int h, ui_color_t color)
{
    if (fb == NULL || w <= 0 || h <= 0) {
        return;
    }
    int x1 = x;
    int y1 = y;
    int x2 = x + w;
    int y2 = y + h;
    if (x1 < 0) x1 = 0;
    if (y1 < 0) y1 = 0;
    if (x2 > width) x2 = width;
    if (y2 > height) y2 = height;

    for (int yy = y1; yy < y2; yy++) {
        uint16_t *row = &fb[yy * width];
        for (int xx = x1; xx < x2; xx++) {
            row[xx] = color;
        }
    }
}

ui_color_t ui_hsv_to_rgb565(float h, float s, float v)
{
    if (s <= 0.0f) {
        uint8_t c = (uint8_t)(v * 255.0f);
        return ui_rgb(c, c, c);
    }

    while (h < 0.0f) {
        h += 360.0f;
    }
    while (h >= 360.0f) {
        h -= 360.0f;
    }

    float c = v * s;
    float x = c * (1.0f - fabsf(fmodf(h / 60.0f, 2.0f) - 1.0f));
    float m = v - c;

    float r, g, b;
    int sector = (int)(h / 60.0f);
    switch (sector) {
    case 0:  r = c; g = x; b = 0.0f; break;
    case 1:  r = x; g = c; b = 0.0f; break;
    case 2:  r = 0.0f; g = c; b = x; break;
    case 3:  r = 0.0f; g = x; b = c; break;
    case 4:  r = x; g = 0.0f; b = c; break;
    default: r = c; g = 0.0f; b = x; break;
    }

    uint8_t rb = (uint8_t)((r + m) * 255.0f);
    uint8_t gb = (uint8_t)((g + m) * 255.0f);
    uint8_t bb = (uint8_t)((b + m) * 255.0f);
    return ui_rgb(rb, gb, bb);
}

void ui_draw_spectrum_bars(uint16_t *fb, int width, int height,
                           const float *bins, int bin_count)
{
    if (fb == NULL || bins == NULL || bin_count <= 0 || width <= 0 || height <= 0) {
        return;
    }

    int bar_width = width / bin_count;
    if (bar_width < 1) {
        bar_width = 1;
    }

    int gap = 1;
    int draw_width = bar_width - gap;
    if (draw_width < 1) {
        draw_width = 1;
    }

    for (int i = 0; i < bin_count; i++) {
        float value = bins[i];
        if (value < 0.0f) {
            value = 0.0f;
        } else if (value > 1.0f) {
            value = 1.0f;
        }

        int bar_height = (int)(value * height);
        if (bar_height > height) {
            bar_height = height;
        }

        int x = i * bar_width + (bar_width - draw_width) / 2;
        int y = height - bar_height;

        /* Rainbow gradient by bin index and height. */
        float base_hue = ((float)i / (float)bin_count) * 240.0f;
        ui_color_t bar_color = ui_hsv_to_rgb565(base_hue, 1.0f, 1.0f);
        ui_color_t top_color = ui_hsv_to_rgb565(base_hue + 60.0f, 1.0f, 1.0f);

        for (int yy = 0; yy < bar_height; yy++) {
            ui_color_t color = bar_color;
            if (yy >= bar_height - 2 && bar_height > 3) {
                color = top_color;
            }
            int py = height - 1 - yy;
            ui_draw_rect(fb, width, height, x, py, draw_width, 1, color);
        }
    }
}
