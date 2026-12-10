#ifndef FRAMEBUFFER_H
#define FRAMEBUFFER_H

#include <stdint.h>

/*
 * Экран (framebuffer), который дал загрузчик Limine.
 * Работает только с 32 битами на пиксель. Возвращает 0 при успехе, -1 если экрана нет.
 */
int fb_init(void);

/* Размеры экрана в пикселях */
uint32_t fb_width(void);
uint32_t fb_height(void);

/* Собрать цвет в формате экрана из компонентов RGB */
uint32_t fb_color(uint8_t r, uint8_t g, uint8_t b);

/* Закрасить прямоугольник. Части, которые выходят за экран, отбрасываются. */
void fb_fill_rect(uint32_t x, uint32_t y, uint32_t w, uint32_t h, uint32_t color);

/* Скопировать count строк пикселей шириной w, начиная с колонки x, из строки src_y в строку dst_y */
void fb_copy_rows(uint32_t dst_y, uint32_t src_y, uint32_t count, uint32_t x, uint32_t w);

#endif
