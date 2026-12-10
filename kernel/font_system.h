#ifndef FONT_SYSTEM_H
#define FONT_SYSTEM_H

/*
 * Шрифт System — растровый шрифт plexOS. Каждый символ занимает
 * 5 пикселей в ширину и 7 пикселей в высоту. Поддерживаются символы ASCII 32–126.
 */
#define SYSTEM_FONT_W 5
#define SYSTEM_FONT_H 7

/* Вернуть 1, если пиксель (row, col) символа c закрашен, иначе 0 */
int font_system_pixel(char c, int row, int col);

#endif
