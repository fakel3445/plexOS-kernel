#include <stdint.h>
#include "limine.h"
#include "console.h"
#include "fs.h"
#include "heap.h"
#include "keyboard.h"
#include "serial.h"
#include "shell.h"

/*
 * Блок запросов к загрузчику Limine (базовая версия протокола).
 * Запрос экрана находится в framebuffer.c. Все запросы попадают в раздел .limine_requests.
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
    serial_puts("plexOS: kernel started\n");

    keyboard_init();  /* клавиатура PS/2: ввод с клавиатуры окна QEMU */
    console_init();   /* экран: текст выводится в окно QEMU */

    heap_init();      /* память для файловой системы */
    fs_init();        /* корень, каталог /home и стартовый файл */

    shell_run();      /* командная строка; из неё не выходим */

    halt_forever();
}
