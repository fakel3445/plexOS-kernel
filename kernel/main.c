#include <stdint.h>
#include "limine.h"
#include "serial.h"

/*
 * Блок запросов к загрузчику Limine. Limine находит эти структуры в ELF-файле
 * ядра и заполняет их до того, как передаст управление нашему коду.
 * Число 3 — версия протокола Limine; берите его из шаблона, который совпадает
 * с вашей версией загрузчика.
 */
__attribute__((used, section(".limine_requests")))
static volatile LIMINE_BASE_REVISION(3);

__attribute__((used, section(".limine_requests_start")))
static volatile LIMINE_REQUESTS_START_MARKER;

__attribute__((used, section(".limine_requests_end")))
static volatile LIMINE_REQUESTS_END_MARKER;

/* Остановить процессор. Инструкция hlt ждёт прерывания и не даёт ядру выполнять код дальше. */
static void halt_forever(void) {
    for (;;) {
        __asm__ volatile ("hlt");
    }
}

/* Точка входа. Limine передаёт управление сюда; возвращаться из этой функции нельзя. */
void _start(void) {
    serial_init();
    serial_puts("Kernel started\n");

    serial_puts("Decimal: ");
    serial_put_dec(12345);
    serial_puts("\n");

    serial_puts("Hex: ");
    serial_put_hex(0xDEADBEEF);
    serial_puts("\n");

    halt_forever();
}
