#include <stdint.h>
#include "io.h"
#include "keyboard.h"

#define PS2_DATA   0x60  /* порт данных: сюда приходят коды клавиш */
#define PS2_STATUS 0x64  /* при чтении — статус, при записи — команды контроллеру */

#define SC_LSHIFT 0x2A   /* скан-код левого Shift */
#define SC_RSHIFT 0x36   /* скан-код правого Shift */
#define SC_CAPS   0x3A   /* скан-код Caps Lock */

static int shift_down;   /* зажата ли клавиша Shift */
static int caps_on;      /* включён ли Caps Lock */
static int extended;    /* пришёл префикс 0xE0: следующий код относится к расширенной клавише */

/* Символы без Shift по скан-кодам набора 1. Индекс — скан-код, 0 — символа нет. */
static const char map_plain[0x3A] = {
    [0x02] = '1', [0x03] = '2', [0x04] = '3', [0x05] = '4', [0x06] = '5',
    [0x07] = '6', [0x08] = '7', [0x09] = '8', [0x0A] = '9', [0x0B] = '0',
    [0x0C] = '-', [0x0D] = '=', [0x0E] = '\b', [0x0F] = '\t', [0x10] = 'q',
    [0x11] = 'w', [0x12] = 'e', [0x13] = 'r', [0x14] = 't', [0x15] = 'y',
    [0x16] = 'u', [0x17] = 'i', [0x18] = 'o', [0x19] = 'p', [0x1A] = '[',
    [0x1B] = ']', [0x1C] = '\n', [0x1E] = 'a', [0x1F] = 's', [0x20] = 'd',
    [0x21] = 'f', [0x22] = 'g', [0x23] = 'h', [0x24] = 'j', [0x25] = 'k',
    [0x26] = 'l', [0x27] = ';', [0x28] = '\'', [0x29] = '`', [0x2B] = '\\',
    [0x2C] = 'z', [0x2D] = 'x', [0x2E] = 'c', [0x2F] = 'v', [0x30] = 'b',
    [0x31] = 'n', [0x32] = 'm', [0x33] = ',', [0x34] = '.', [0x35] = '/',
    [0x39] = ' ',
};

/* Символы, которые клавиши дают вместе с Shift. Буквы здесь не нужны: их меняет Caps Lock. */
static const char map_shift[0x3A] = {
    [0x02] = '!', [0x03] = '@', [0x04] = '#', [0x05] = '$', [0x06] = '%',
    [0x07] = '^', [0x08] = '&', [0x09] = '*', [0x0A] = '(', [0x0B] = ')',
    [0x0C] = '_', [0x0D] = '+', [0x1A] = '{', [0x1B] = '}', [0x27] = ':',
    [0x28] = '"', [0x29] = '~', [0x2B] = '|', [0x33] = '<', [0x34] = '>',
    [0x35] = '?',
};

/* Ждать, пока контроллер освободит буфер для команды */
static void wait_input_ready(void) {
    while (inb(PS2_STATUS) & 0x02) {
        /* ждём */
    }
}

void keyboard_init(void) {
    /* Убрать байты, которые остались в буфере после загрузки */
    while (inb(PS2_STATUS) & 0x01) {
        (void)inb(PS2_DATA);
    }
    wait_input_ready();
    outb(PS2_STATUS, 0xAE);  /* команда контроллеру: включить первый порт PS/2 */
    wait_input_ready();
    outb(PS2_DATA, 0xF4);    /* команда клавиатуре: включить сканирование клавиш */
}

/* Перевести скан-код в символ с учётом Shift и Caps Lock. Возвращает 0, если символа нет. */
static char translate(uint8_t code) {
    if (code >= sizeof map_plain) {
        return 0;
    }
    if (shift_down && map_shift[code] != 0) {
        return map_shift[code];
    }
    char c = map_plain[code];
    if (c >= 'a' && c <= 'z' && (shift_down ^ caps_on)) {
        return (char)(c - 'a' + 'A');  /* буква заглавная, если Shift и Caps Lock «складываются» */
    }
    return c;
}

int keyboard_read(char *out) {
    for (;;) {
        uint8_t status = inb(PS2_STATUS);
        if ((status & 0x01) == 0) {
            return 0;              /* в буфере ничего нет */
        }
        uint8_t data = inb(PS2_DATA);
        if (status & 0x20) {
            continue;              /* это байт от мыши: клавиатура его пропускает */
        }

        if (data == 0xE0) {
            extended = 1;          /* префикс: следующий код относится к стрелкам и т. п. */
            continue;
        }
        if (extended) {
            extended = 0;
            if (data == 0x1C) {    /* Enter на цифровой клавиатуре */
                *out = '\n';
                return 1;
            }
            continue;              /* остальные расширенные клавиши пока не используем */
        }

        if (data & 0x80) {         /* код отпускания: старший бит равен 1 */
            uint8_t code = data & 0x7F;
            if (code == SC_LSHIFT || code == SC_RSHIFT) {
                shift_down = 0;
            }
            continue;
        }

        if (data == SC_LSHIFT || data == SC_RSHIFT) {
            shift_down = 1;
            continue;
        }
        if (data == SC_CAPS) {
            caps_on = !caps_on;
            continue;
        }

        char c = translate(data);
        if (c != 0) {
            *out = c;
            return 1;
        }
    }
}
