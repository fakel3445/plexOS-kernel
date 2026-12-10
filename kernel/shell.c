#include <stddef.h>
#include <stdint.h>
#include "commands.h"
#include "fs.h"
#include "serial.h"
#include "shell.h"

#define LINE_MAX 256  /* максимальная длина строки, которую можно ввести */
#define ARGS_MAX 16   /* максимум аргументов в одной команде */

/* Приглашение вида "myos:/home> " */
static void print_prompt(void) {
    char path[FS_PATH_MAX];
    if (fs_get_path(fs_cwd(), path, sizeof path) != FS_OK) {
        path[0] = '?';
        path[1] = '\0';
    }
    serial_puts("myos:");
    serial_puts(path);
    serial_puts("> ");
}

/*
 * Читает одну строку. Поддерживает Enter и Backspace, остальные управляющие
 * символы игнорирует. Эхо выводим сами: QEMU не показывает введённые символы.
 */
static void read_line(char *buf, size_t size) {
    size_t len = 0;
    for (;;) {
        uint8_t c = serial_getc();
        if (c == '\r' || c == '\n') {
            serial_puts("\n");
            break;
        }
        if (c == 0x08 || c == 0x7F) {         /* Backspace или Delete */
            if (len > 0) {
                len--;
                serial_puts("\b \b");          /* стереть последний символ на экране */
            }
            continue;
        }
        if (c < 0x20 || c > 0x7E) {           /* управляющие и не-ASCII байты пропускаем */
            continue;
        }
        if (len + 1 < size) {                 /* оставляем место под '\0' */
            buf[len] = (char)c;
            len++;
            serial_putc((char)c);
        }
    }
    buf[len] = '\0';
}

/*
 * Разбивает строку на аргументы прямо в буфере: пробелы заменяются на '\0'.
 * Возвращает число аргументов или -1, если их больше max_args.
 */
static int split_line(char *line, char **argv, int max_args) {
    int argc = 0;
    char *p = line;
    while (*p != '\0') {
        while (*p == ' ') {
            p++;
        }
        if (*p == '\0') {
            break;
        }
        if (argc == max_args) {
            return -1;
        }
        argv[argc] = p;
        argc++;
        while (*p != '\0' && *p != ' ') {
            p++;
        }
        if (*p != '\0') {
            *p = '\0';
            p++;
        }
    }
    return argc;
}

/* Разобрать строку и выполнить команду */
static void run_line(char *line) {
    char *argv[ARGS_MAX];
    int argc = split_line(line, argv, ARGS_MAX);
    if (argc < 0) {
        serial_puts("error: too many arguments\n");
        return;
    }
    if (argc == 0) {
        return;  /* пустая строка: просто новое приглашение */
    }

    const command_t *cmd = commands_find(argv[0]);
    if (cmd == NULL) {
        serial_puts(argv[0]);
        serial_puts(": command not found (type 'help')\n");
        return;
    }
    cmd->fn(argc, argv);
}

void shell_run(void) {
    char line[LINE_MAX];
    serial_puts("MyOS shell. Type 'help' to see the list of commands.\n");
    for (;;) {
        print_prompt();
        read_line(line, sizeof line);
        run_line(line);
    }
}
