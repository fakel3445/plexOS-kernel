#ifndef CONSOLE_H
#define CONSOLE_H

#include <stddef.h>
#include <stdint.h>

/*
 * Консоль plexOS. Текст выводится на экран (framebuffer) и дублируется в serial,
 * чтобы было удобно отлаживать. Если экрана нет, вывод идёт только в serial.
 */
void console_init(void);

/* Очистить экран и поставить курсор в левый верхний угол */
void console_clear(void);

void console_putc(char c);
void console_puts(const char *s);
void console_put_dec(uint64_t value);

/* Включить (1) или выключить (0) акцентный цвет текста */
void console_set_accent(int on);

/* Ждать очередной символ: с клавиатуры окна QEMU или из serial-порта */
char console_getc(void);

/* Вывод ошибки: печатается на экране, даже когда вывод команды перенаправлен в файл */
void console_error(const char *s);

/* Начать перенаправление: весь вывод копится в буфере, на экран ничего не попадает */
void console_capture_begin(void);

/* Завершить перенаправление. Возвращает 1, если буфер переполнился, иначе 0. */
int console_capture_end(const char **data, size_t *len);

#endif
