#include <stddef.h>
#include <stdint.h>
#include "limine.h"
#include "framebuffer.h"

/*
 * Запрос к Limine: попросить у загрузчика экран.
 * Limine заполнит поле response до того, как управление перейдёт к ядру.
 */
__attribute__((used, section(".limine_requests")))
static volatile struct limine_framebuffer_request framebuffer_request = {
    .id = LIMINE_FRAMEBUFFER_REQUEST,
    .revision = 0
};

static uint8_t *fb_base;    /* адрес первого пикселя экрана */
static uint32_t fb_w;       /* ширина в пикселях */
static uint32_t fb_h;       /* высота в пикселях */
static uint64_t fb_pitch;   /* сколько байт занимает одна строка пикселей */
static uint8_t fb_rsize;    /* сколько бит занимает красный цвет */
static uint8_t fb_rshift;   /* с какого бита начинается красный цвет */
static uint8_t fb_gsize;
static uint8_t fb_gshift;
static uint8_t fb_bsize;
static uint8_t fb_bshift;

int fb_init(void) {
    struct limine_framebuffer_response *resp = framebuffer_request.response;
    if (resp == NULL || resp->framebuffer_count == 0) {
        return -1;
    }
    struct limine_framebuffer *f = resp->framebuffers[0];
    if (f->bpp != 32) {
        return -1;  /* поддерживаем только 32 бита на пиксель */
    }

    fb_base = f->address;
    fb_w = (uint32_t)f->width;
    fb_h = (uint32_t)f->height;
    fb_pitch = f->pitch;
    fb_rsize = f->red_mask_size;
    fb_rshift = f->red_mask_shift;
    fb_gsize = f->green_mask_size;
    fb_gshift = f->green_mask_shift;
    fb_bsize = f->blue_mask_size;
    fb_bshift = f->blue_mask_shift;
    return 0;
}

uint32_t fb_width(void) {
    return fb_w;
}

uint32_t fb_height(void) {
    return fb_h;
}

uint32_t fb_color(uint8_t r, uint8_t g, uint8_t b) {
    /* Экран может расставлять биты цвета по-разному, поэтому берём расположение из Limine */
    return ((uint32_t)(r >> (8 - fb_rsize)) << fb_rshift)
         | ((uint32_t)(g >> (8 - fb_gsize)) << fb_gshift)
         | ((uint32_t)(b >> (8 - fb_bsize)) << fb_bshift);
}

void fb_fill_rect(uint32_t x, uint32_t y, uint32_t w, uint32_t h, uint32_t color) {
    if (x >= fb_w || y >= fb_h) {
        return;
    }
    if (w > fb_w - x) {
        w = fb_w - x;
    }
    if (h > fb_h - y) {
        h = fb_h - y;
    }
    for (uint32_t row = y; row < y + h; row++) {
        uint32_t *line = (uint32_t *)(fb_base + (uint64_t)row * fb_pitch);
        for (uint32_t col = x; col < x + w; col++) {
            line[col] = color;
        }
    }
}

void fb_copy_rows(uint32_t dst_y, uint32_t src_y, uint32_t count, uint32_t x, uint32_t w) {
    /* Строки идут сверху вниз; при сдвиге вверх (dst_y < src_y) это не портит данные */
    for (uint32_t i = 0; i < count; i++) {
        uint32_t *dst = (uint32_t *)(fb_base + (uint64_t)(dst_y + i) * fb_pitch) + x;
        uint32_t *src = (uint32_t *)(fb_base + (uint64_t)(src_y + i) * fb_pitch) + x;
        for (uint32_t k = 0; k < w; k++) {
            dst[k] = src[k];
        }
    }
}
