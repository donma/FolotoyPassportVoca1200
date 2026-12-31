#include "ui_renderer.h"
#include "battery_status.h"
#include "word_store.h"
#include "bsp_display.h"
#include "bsp_pins.h"
#include "esp_heap_caps.h"
#include "esp_lcd_panel_ops.h"
#include "esp_lcd_panel_io.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "miniz.h"
#include "rom/tjpgd.h"
#include <string.h>

#define BODY_H 292
#define STRIP 16
#define UI_BACKGROUND 0x0000
#define UI_FOREGROUND 0xffff
#define UI_PROGRESS_BLUE 0x3dff
#define UI_PROGRESS_TRACK 0x192b
static const char *TAG = "ui";
static uint8_t raster[BSP_LCD_W * BODY_H / 8], compressed[4096];
static uint8_t *strip;
static SemaphoreHandle_t sent;
/* The ROM one-shot inflate helper puts a large decompressor on the caller's
 * stack. UI rendering is serialized, so reuse static storage for inflation
 * and JPEG decoding. */
static union {
    tinfl_decompressor inflater;
    uint32_t jpeg_pool[2048];
} workspace;

static bool inflate_raster(size_t input_size) {
    size_t output_size = sizeof(raster);
    tinfl_init(&workspace.inflater);
    tinfl_status status = tinfl_decompress(&workspace.inflater, compressed + 4, &input_size,
        raster, raster, &output_size,
        TINFL_FLAG_PARSE_ZLIB_HEADER | TINFL_FLAG_USING_NON_WRAPPING_OUTPUT_BUF);
    return status == TINFL_STATUS_DONE && output_size == sizeof(raster);
}

static bool done(esp_lcd_panel_io_handle_t io, esp_lcd_panel_io_event_data_t *event, void *user) {
    BaseType_t wake = pdFALSE;
    xSemaphoreGiveFromISR(sent, &wake);
    return wake == pdTRUE;
}

bool ui_init(void) {
    if (bsp_display_init() != ESP_OK) return false;
    sent = xSemaphoreCreateBinary();
    strip = heap_caps_malloc(BSP_LCD_W * STRIP * 2, MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL);
    if (!sent || !strip) return false;
    esp_lcd_panel_io_callbacks_t cb = { .on_color_trans_done = done };
    return esp_lcd_panel_io_register_event_callbacks(bsp_display_io(), &cb, NULL) == ESP_OK;
}

static void pixel(int x, int y, uint16_t c, int top) {
    if (x < 0 || x >= BSP_LCD_W || y < top || y >= top + STRIP || y >= BSP_LCD_H) return;
    size_t n = ((size_t)(y - top) * BSP_LCD_W + x) * 2;
    strip[n] = c >> 8; strip[n + 1] = c & 255;
}

/* Small fallback glyphs for a readable error state when a raster is corrupt. */
static const uint8_t letters[26][7] = {
 {14,17,17,31,17,17,17},{30,17,17,30,17,17,30},{14,17,16,16,16,17,14},
 {30,17,17,17,17,17,30},{31,16,16,30,16,16,31},{31,16,16,30,16,16,16},
 {14,17,16,23,17,17,15},{17,17,17,31,17,17,17},{31,4,4,4,4,4,31},
 {7,2,2,2,18,18,12},{17,18,20,24,20,18,17},{16,16,16,16,16,16,31},
 {17,27,21,21,17,17,17},{17,25,21,19,17,17,17},{14,17,17,17,17,17,14},
 {30,17,17,30,16,16,16},{14,17,17,17,21,18,13},{30,17,17,30,20,18,17},
 {15,16,16,14,1,1,30},{31,4,4,4,4,4,4},{17,17,17,17,17,17,14},
 {17,17,17,17,17,10,4},{17,17,17,21,21,27,17},{17,17,10,4,10,17,17},
 {17,17,10,4,4,4,4},{31,1,2,4,8,16,31}
};
static const uint8_t digits[10][7] = {
 {14,17,19,21,25,17,14},{4,12,4,4,4,4,14},{14,17,1,2,4,8,31},
 {30,1,1,14,1,1,30},{2,6,10,18,31,2,2},{31,16,16,30,1,1,30},
 {14,16,16,30,17,17,14},{31,1,2,4,8,8,8},{14,17,17,14,17,17,14},
 {14,17,17,15,1,1,14}
};
static const uint8_t percent_glyph[7] = {17,2,4,4,8,16,17};
static const uint8_t slash_glyph[7] = {1,1,2,4,8,16,16};

static void glyph_color(const uint8_t rows[7], int x, int y, int top, uint16_t color) {
    for (int r = 0; r < 7; ++r)
        for (int c = 0; c < 5; ++c)
            if (rows[r] & (16 >> c))
                for (int dy = 0; dy < 2; ++dy)
                    for (int dx = 0; dx < 2; ++dx)
                        pixel(x + c*2 + dx, y + r*2 + dy, color, top);
}
static void glyph(const uint8_t rows[7], int x, int y, int top) {
    glyph_color(rows, x, y, top, UI_FOREGROUND);
}

/* Condensed text keeps the word number and progress bar on the same line. */
static void narrow_glyph(const uint8_t rows[7], int x, int top) {
    for (int r = 0; r < 7; ++r)
        for (int c = 0; c < 5; ++c)
            if (rows[r] & (16 >> c)) {
                pixel(x+c, 7+r*2, UI_FOREGROUND, top);
                pixel(x+c, 8+r*2, UI_FOREGROUND, top);
            }
}
static int narrow_number(uint32_t value, int x, int top) {
    uint32_t divisor = 1;
    while (value / divisor >= 10 && divisor <= UINT32_MAX / 10) divisor *= 10;
    do {
        narrow_glyph(digits[value / divisor], x, top);
        x += 6;
        value %= divisor;
        divisor /= 10;
    } while (divisor);
    return x;
}
static int counter_pixels(int top, uint32_t index, uint32_t count) {
    int x = narrow_number(count && index < count ? index + 1 : 0, 8, top);
    narrow_glyph(slash_glyph, x, top);
    x = narrow_number(count, x + 6, top) + 6;
    return x < 68 ? 68 : x;
}

static void battery_pixels(int top, int battery) {
    battery_band_t band = battery_band(battery);
    if (band == BATTERY_UNKNOWN) return;
    uint16_t color = band == BATTERY_LOW ? 0xf800 : band == BATTERY_MEDIUM ? 0xffe0 :
                     band == BATTERY_HIGH ? 0x07e0 : 0x8410;
    int n = battery == 100 ? 4 : battery >= 10 ? 3 : 2;
    int x = 232 - (n * 12 - 2);
    if (battery == 100) { glyph_color(digits[1], x, 7, top, color); x += 12; }
    if (battery >= 10) { glyph_color(digits[(battery / 10) % 10], x, 7, top, color); x += 12; }
    glyph_color(digits[battery % 10], x, 7, top, color); x += 12;
    glyph_color(percent_glyph, x, 7, top, color);
}

/* The header is 28 pixels high and can be refreshed without redrawing the word. */
static void header_pixels(int top, uint32_t index, uint32_t count, int battery, int volume) {
    if (top >= 28) return;
    int start = counter_pixels(top, index, count);
    if (volume >= 0 && volume <= 99) {
        glyph(letters['V'-'A'], start, 7, top);
        glyph(letters['O'-'A'], start+12, 7, top);
        glyph(letters['L'-'A'], start+24, 7, top);
        int x = start + 42;
        if (volume >= 10) { glyph(digits[volume/10], x, 7, top); x += 12; }
        glyph(digits[volume%10], x, 7, top);
        glyph(percent_glyph, x+12, 7, top);
    } else {
        int width = 174 - start;
        for (int y = 12; y < 16; ++y)
            for (int x = start; x < 174; ++x)
                pixel(x, y, count && (uint64_t)(x-start)*count < ((uint64_t)index+1)*width ? UI_PROGRESS_BLUE : UI_PROGRESS_TRACK, top);
    }
    battery_pixels(top, battery);
}

static void show_header(uint32_t index, uint32_t count, int battery, int volume) {
    if (!strip || !sent) return;
    for (int top = 0; top < 28; top += STRIP) {
        int bottom = top + STRIP < 28 ? top + STRIP : 28;
        memset(strip, UI_BACKGROUND, BSP_LCD_W * (bottom-top) * 2);
        header_pixels(top, index, count, battery, volume);
        if (esp_lcd_panel_draw_bitmap(bsp_display_panel(), 0, top, BSP_LCD_W, bottom, strip) != ESP_OK ||
            xSemaphoreTake(sent, pdMS_TO_TICKS(500)) != pdTRUE) {
            ESP_LOGE(TAG, "LCD header transfer failed");
            return;
        }
    }
}

void ui_show_volume(uint8_t volume, int battery, uint32_t index, uint32_t count) {
    show_header(index, count, battery, volume);
}
void ui_show_header(uint32_t index, uint32_t count, int battery) {
    show_header(index, count, battery, -1);
}
static void fallback(const char *text, int top) {
    int x = 8, y = 130;
    for (int i = 0; text[i] && i < 36; ++i, x += 6) {
        char c = text[i]; if (c >= 'a' && c <= 'z') c -= 32;
        if (c < 'A' || c > 'Z') continue;
        for (int r = 0; r < 7; ++r)
            for (int b = 0; b < 5; ++b)
                if (letters[c-'A'][r] & (16 >> b)) pixel(x+b, y+r, UI_FOREGROUND, top);
    }
}

typedef struct { const asset_pack_t *pack; asset_entry_t entry; uint32_t pos; } picture_t;
static picture_t pic;
static JDEC jpeg;
static UINT jpeg_input(JDEC *dec, BYTE *buf, UINT n) {
    picture_t *p = dec->device;
    if (n > p->entry.length - p->pos) n = p->entry.length - p->pos;
    if (buf && n && !asset_read(p->pack, p->entry.offset + p->pos, buf, n)) return 0;
    p->pos += n;
    return n;
}
static UINT jpeg_output(JDEC *dec, void *bitmap, JRECT *r) {
    unsigned w = r->right - r->left + 1, h = r->bottom - r->top + 1;
    if (r->right >= 224 || r->bottom >= 150 || w*h*2 > BSP_LCD_W*STRIP*2) return 0;
    const uint8_t *src = bitmap; /* ROM decoder produces RGB888. */
    for (unsigned i = 0; i < w*h; ++i) {
        uint16_t c = ((src[3*i] & 0xf8) << 8) | ((src[3*i+1] & 0xfc) << 3) | (src[3*i+2] >> 3);
        strip[2*i] = c >> 8; strip[2*i+1] = c;
    }
    if (esp_lcd_panel_draw_bitmap(bsp_display_panel(), 8+r->left, 30+r->top,
            9+r->right, 31+r->bottom, strip) != ESP_OK ||
        xSemaphoreTake(sent, pdMS_TO_TICKS(500)) != pdTRUE) return 0;
    return 1;
}
/* The icon payload contains an RGB565 palette and a zlib-compressed 64x64
 * index raster. The word raster is no longer needed when this runs. */
static bool icon_show(void) {
    if (pic.entry.length < 133 || pic.entry.length > sizeof(compressed) ||
        !asset_read(pic.pack, pic.entry.offset, compressed, pic.entry.length) ||
        memcmp(compressed, "E64\x01", 4) != 0) return false;
    size_t in = pic.entry.length - 132, out = 4096;
    tinfl_init(&workspace.inflater);
    if (tinfl_decompress(&workspace.inflater, compressed + 132, &in, raster, raster, &out,
        TINFL_FLAG_PARSE_ZLIB_HEADER | TINFL_FLAG_USING_NON_WRAPPING_OUTPUT_BUF) != TINFL_STATUS_DONE ||
        out != 4096) return false;
    for (int top = 36; top < 164; top += STRIP) {
        for (int y = top; y < top + STRIP; ++y) {
            for (int x = 56; x < 184; ++x) {
                unsigned index = raster[((y - 36) / 2) * 64 + (x - 56) / 2];
                if (index >= 64) return false;
                uint16_t c = compressed[4 + index * 2] | (uint16_t)compressed[5 + index * 2] << 8;
                size_t dst = ((size_t)(y - top) * 128 + x - 56) * 2;
                strip[dst] = c >> 8; strip[dst + 1] = c;
            }
        }
        if (esp_lcd_panel_draw_bitmap(bsp_display_panel(), 56, top, 184, top + STRIP, strip) != ESP_OK ||
            xSemaphoreTake(sent, pdMS_TO_TICKS(500)) != pdTRUE) return false;
    }
    return true;
}
static void picture_show(uint32_t id) {
    if (id == UINT32_MAX) return;
    pic.pack = image_pack(); pic.pos = 0;
    if (!asset_find(pic.pack, id, &pic.entry) || (pic.entry.format != 3 && pic.entry.format != 4) ||
        !asset_check(pic.pack, pic.entry.offset, pic.entry.length, pic.entry.crc)) return;
    if (pic.entry.format == 4) {
        if (!icon_show()) ESP_LOGW(TAG, "Icon decode failed");
        return;
    }
    if (jd_prepare(&jpeg, jpeg_input, workspace.jpeg_pool, sizeof(workspace.jpeg_pool), &pic) != JDR_OK ||
        jpeg.width != 224 || jpeg.height != 150 ||
        jd_decomp(&jpeg, jpeg_output, 0) != JDR_OK) {
        ESP_LOGW(TAG, "JPEG decode failed");
        /* Clear any partially decoded image. */
        memset(strip, 0, BSP_LCD_W * STRIP * 2);
        for (int y = 30; y < 180; y += STRIP) {
            int bottom = y + STRIP < 180 ? y + STRIP : 180;
            if (esp_lcd_panel_draw_bitmap(bsp_display_panel(), 8, y, 232, bottom, strip) != ESP_OK ||
                xSemaphoreTake(sent, pdMS_TO_TICKS(500)) != pdTRUE) break;
        }
    }
}

void ui_show(uint32_t index, uint32_t count, int battery) {
    if (!strip || !sent) return;
    word_entry_t word = {0};
    bool valid = word_get(index, &word);
    if (valid && word.raster_length >= 5 && word.raster_length <= sizeof(compressed) &&
        asset_read(word_pack(), word.raster_offset, compressed, word.raster_length)) {
        uint16_t w, h; memcpy(&w, compressed, 2); memcpy(&h, compressed + 2, 2);
        valid = w == BSP_LCD_W && h == BODY_H && inflate_raster(word.raster_length - 4);
    } else valid = false;
    for (int top = 0; top < BSP_LCD_H; top += STRIP) {
        int lines = BSP_LCD_H - top < STRIP ? BSP_LCD_H - top : STRIP;
        /* The background is RGB565 black, so both bytes are zero. */
        memset(strip, UI_BACKGROUND, BSP_LCD_W * lines * 2);
        if (valid) {
            for (int y = top; y < top + lines; ++y) {
                if (y >= 28) {
                    for (int x = 0; x < BSP_LCD_W; ++x) {
                        size_t bit = (size_t)(y - 28) * BSP_LCD_W + x;
                        if (raster[bit >> 3] & (0x80 >> (bit & 7))) pixel(x, y, UI_FOREGROUND, top);
                    }
                }
            }
        } else fallback("RESOURCE ERROR", top);
        header_pixels(top, index, count, battery, -1);
        if (esp_lcd_panel_draw_bitmap(bsp_display_panel(), 0, top, BSP_LCD_W, top + lines, strip) != ESP_OK ||
            xSemaphoreTake(sent, pdMS_TO_TICKS(500)) != pdTRUE) {
            ESP_LOGE(TAG, "LCD transfer failed");
            return;
        }
    }
    if (valid) picture_show(word.image_id);
}
