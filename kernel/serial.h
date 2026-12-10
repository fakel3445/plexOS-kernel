#ifndef SERIAL_H
#define SERIAL_H

#include <stdint.h>

/* Инициализация COM1. После вызова можно выводить текст и читать ввод. */
void serial_init(void);

/* Вывести один символ. Символ '\n' превращается в CR+LF, как ожидают терминалы. */
void serial_putc(char c);

/* Вывести строку с нулевым байтом в конце. */
void serial_puts(const char *s);

/* Вывести число в шестнадцатеричной записи, например 0x00000000DEADBEEF. */
void serial_put_hex(uint64_t value);

/* Вывести число в десятичной записи. */
void serial_put_dec(uint64_t value);

/* Есть ли во входном буфере COM1 символ: 1 — да, 0 — нет. Функция не ждёт. */
int serial_data_ready(void);

/* Прочитать один символ из COM1. Ждёт, пока символ не придёт. */
uint8_t serial_getc(void);

#endif
