#ifndef SERIAL_H
#define SERIAL_H

#include <stdint.h>

/* Инициализация COM1. После вызова можно выводить текст. */
void serial_init(void);

/* Вывести один символ. Символ '\n' превращается в CR+LF, как ожидают терминалы. */
void serial_putc(char c);

/* Вывести строку с нулевым байтом в конце. */
void serial_puts(const char *s);

/* Вывести число в шестнадцатеричной записи, например 0x00000000DEADBEEF. */
void serial_put_hex(uint64_t value);

/* Вывести число в десятичной записи. */
void serial_put_dec(uint64_t value);

#endif
