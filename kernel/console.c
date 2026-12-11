#include <stddef.h>
#include <stdint.h>
#include "console.h"
#include "font_system.h"
#include "framebuffer.h"
#include "keyboard.h"
#include "serial.h"

#define FONT_SCALE 2                               /* размер одного пикселя шрифта на экране */
#define CELL_W ((SYSTEM_FONT_W + 1) * FONT_SCALE)  /* клетка символа: ширина шрифта и пустой столбец */
#define CELL_H ((SYSTEM_FONT_H + 1) * FONT_SCALE)  /* клетка символа: высота шрифта и пустая строка */
#define MARGIN 8                                   /* отступ текста от краёв экрана */
#define CAPTURE_MAX 4096                           /* сколько байт вывода сохранит одна команда с '>' */

static int screen_ok;           /* 1 — есть экран, 0 — вывод только в serial */
static uint32_t cols;           /* сколько символов помещается в строку */
static uint32_t rows;           /* сколько строк помещается на экран */
static uint32_t cur_col;        /* позиция курсора: колонка */
static uint32_t cur_row;        /* позиция курсора: строка */
static int accent;              /* 1 — писать акцентным цветом (путь в приглашении) */
static int mirror_serial = 1;   /* 1 — дублировать вывод в serial */

static int capturing;           /* 1 — вывод сейчас идёт в буфер перенаправления */
static char capture_buf[CAPTURE_MAX];
static size_t capture_len;
static int capture_overflow;

/* Цвета plexOS: тёмно-синий фон, светлый текст и голубой акцент */
static uint32_t bg_color(void) {
    return fb_color(0x14, 0x1E, 0x2B);
}

static uint32_t fg_color(void) {
    return accent ? fb_color(0x6F, 0xC6, 0xFF) : fb_color(0xE6, 0xEC, 0xF2);
}

static uint32_t cursor_color(void) {
    return fb_color(0xE6, 0xEC, 0xF2);
}

/* Нарисовать символ в клетке (col, row). Сначала очищаем клетку фоном, потом рисуем пиксели. */
static void draw_cell(uint32_t col, uint32_t row, char c, uint32_t fg, uint32_t bg) {
    uint32_t x0 = MARGIN + col * CELL_W;
    uint32_t y0 = MARGIN + row * CELL_H;
    fb_fill_rect(x0, y0, CELL_W, CELL_H, bg);
    for (int r = 0; r < SYSTEM_FONT_H; r++) {
        for (int k = 0; k < SYSTEM_FONT_W; k++) {
            if (font_system_pixel(c, r, k)) {
                fb_fill_rect(x0 + k * FONT_SCALE, y0 + r * FONT_SCALE, FONT_SCALE, FONT_SCALE, fg);
            }
        }
    }
}

/* Курсор — подчёркивание в двух нижних строках клетки. Там шрифт всегда пустой. */
static void draw_cursor(uint32_t color) {
    uint32_t x0 = MARGIN + cur_col * CELL_W;
    uint32_t y0 = MARGIN + cur_row * CELL_H;
    fb_fill_rect(x0, y0 + CELL_H - FONT_SCALE, CELL_W, FONT_SCALE, color);
}

static void show_cursor(void) {
    if (screen_ok) {
        draw_cursor(cursor_color());
    }
}

static void hide_cursor(void) {
    if (screen_ok) {
        draw_cursor(bg_color());
    }
}

/* Сдвинуть текст на одну строку вверх и очистить освободившуюся последнюю строку */
static void scroll_up(void) {
    uint32_t text_w = cols * CELL_W;
    fb_copy_rows(MARGIN, MARGIN + CELL_H, (rows - 1) * CELL_H, MARGIN, text_w);
    fb_fill_rect(MARGIN, MARGIN + (rows - 1) * CELL_H, text_w, CELL_H, bg_color());
}

/* Перейти в начало следующей строки. Если экран заполнен, текст прокручивается. */
static void newline(void) {
    cur_col = 0;
    if (cur_row + 1 < rows) {
        cur_row++;
    } else {
        scroll_up();
    }
}

/* Нарисовать символ в позиции курсора и сдвинуть курсор вправо */
static void put_char(char c) {
    if (cur_col >= cols) {
        newline();  /* строка заполнена: переносим символ на следующую */
    }
    draw_cell(cur_col, cur_row, c, fg_color(), bg_color());
    cur_col++;
}

void console_init(void) {
    if (fb_init() != 0) {
        serial_puts("plexOS: no framebuffer found, the console works over serial only\n");
        screen_ok = 0;
        return;
    }
    cols = (fb_width() - 2 * MARGIN) / CELL_W;
    rows = (fb_height() - 2 * MARGIN) / CELL_H;
    screen_ok = 1;
    console_clear();
}

void console_clear(void) {
    if (capturing) {
        return;  /* при перенаправлении команда CLS ничего не делает */
    }
    if (mirror_serial) {
        serial_puts("\x1b[2J\x1b[H");  /* ANSI: очистить терминал и поставить курсор в начало */
    }
    if (!screen_ok) {
        return;
    }
    fb_fill_rect(0, 0, fb_width(), fb_height(), bg_color());
    cur_col = 0;
    cur_row = 0;
    show_cursor();
}

void console_putc(char c) {
    if (capturing) {
        if (capture_len < CAPTURE_MAX) {
            capture_buf[capture_len] = c;
            capture_len++;
        } else {
            capture_overflow = 1;
        }
        return;
    }
    if (mirror_serial) {
        serial_putc(c);
    }
    if (!screen_ok) {
        return;
    }

    hide_cursor();
    switch (c) {
    case '\n':
        newline();
        break;
    case '\r':
        cur_col = 0;
        break;
    case '\b':
        if (cur_col > 0) {
            cur_col--;
            draw_cell(cur_col, cur_row, ' ', fg_color(), bg_color());
        }
        break;
    case '\t':
        for (int i = 0; i < 4; i++) {
            put_char(' ');
        }
        break;
    default:
        if ((uint8_t)c >= 0x20 && (uint8_t)c <= 0x7E) {
            put_char(c);
        }
        break;
    }
    show_cursor();
}

void console_puts(const char *s) {
    while (*s != '\0') {
        console_putc(*s);
        s++;
    }
}

void console_put_dec(uint64_t value) {
    char buf[20];  /* максимум 20 десятичных цифр у 64-битного числа */
    int len = 0;
    do {
        buf[len] = (char)('0' + value % 10);
        len++;
        value /= 10;
    } while (value != 0);
    while (len > 0) {
        len--;
        console_putc(buf[len]);
    }
}

void console_set_accent(int on) {
    accent = on ? 1 : 0;
}

char console_getc(void) {
    for (;;) {
        char c;
        if (keyboard_read(&c)) {
            return c;
        }
        if (serial_data_ready()) {
            return (char)serial_getc();
        }
    }
}

void console_error(const char *s) {
    int saved = capturing;
    capturing = 0;   /* ошибки всегда идут на экран, даже при перенаправлении */
    console_puts(s);
    capturing = saved;
}

void console_capture_begin(void) {
    capturing = 1;
    capture_len = 0;
    capture_overflow = 0;
}

int console_capture_end(const char **data, size_t *len) {
    capturing = 0;
    *data = capture_buf;
    *len = capture_len;
    return capture_overflow;
}
