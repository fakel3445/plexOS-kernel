#include <stdint.h>
#include "io.h"
#include "serial.h"

/* Базовый адрес первого последовательного порта в пространстве портов ввода-вывода */
#define COM1 0x3F8

void serial_init(void) {
    outb(COM1 + 1, 0x00);  /* запретить прерывания от UART */
    outb(COM1 + 3, 0x80);  /* включить DLAB: порты 0 и 1 теперь задают скорость */
    outb(COM1 + 0, 0x01);  /* делитель 1 → 115200 бод (младший байт) */
    outb(COM1 + 1, 0x00);  /* делитель, старший байт */
    outb(COM1 + 3, 0x03);  /* 8 бит данных, без чётности, 1 стоп-бит, DLAB выключить */
    outb(COM1 + 2, 0xC7);  /* включить FIFO-буферы и очистить их */
    outb(COM1 + 4, 0x0B);  /* включить линии DTR, RTS и OUT2 */
}

/* Записать один байт, дождавшись, пока передатчик освободится */
static void serial_write_byte(uint8_t b) {
    /* Бит 5 регистра статуса LSR (COM1 + 5) означает, что передатчик свободен */
    while ((inb(COM1 + 5) & 0x20) == 0) {
    }
    outb(COM1, b);
}

void serial_putc(char c) {
    if (c == '\n') {
        serial_write_byte('\r');
    }
    serial_write_byte((uint8_t)c);
}

void serial_puts(const char *s) {
    while (*s != '\0') {
        serial_putc(*s);
        s++;
    }
}

void serial_put_hex(uint64_t value) {
    static const char digits[] = "0123456789ABCDEF";
    serial_puts("0x");
    for (int shift = 60; shift >= 0; shift -= 4) {
        serial_putc(digits[(value >> shift) & 0xF]);
    }
}

void serial_put_dec(uint64_t value) {
    char buf[20];  /* максимум 20 десятичных цифр у 64-битного числа */
    int len = 0;

    do {
        buf[len] = (char)('0' + value % 10);
        len++;
        value /= 10;
    } while (value != 0);

    /* Цифры получены в обратном порядке, выводим их с конца буфера */
    while (len > 0) {
        len--;
        serial_putc(buf[len]);
    }
}

int serial_data_ready(void) {
    /* Бит 0 регистра LSR: в приёмном буфере есть принятый байт */
    return (inb(COM1 + 5) & 0x01) != 0;
}

uint8_t serial_getc(void) {
    while (!serial_data_ready()) {
    }
    return inb(COM1);
}
