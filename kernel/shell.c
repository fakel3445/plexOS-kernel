#include <stddef.h>
#include <stdint.h>
#include "commands.h"
#include "console.h"
#include "fs.h"
#include "shell.h"

#define LINE_MAX 256  /* максимальная длина строки, которую можно ввести */
#define ARGS_MAX 16   /* максимум аргументов в одной команде */

/* Приглашение: путь к текущему каталогу акцентным цветом и знак ">" */
static void print_prompt(void) {
    char path[FS_PATH_MAX];
    if (fs_get_path(fs_cwd(), path, sizeof path) != FS_OK) {
        path[0] = '?';
        path[1] = '\0';
    }
    console_set_accent(1);
    console_puts(path);
    console_set_accent(0);
    console_puts("> ");
}

/*
 * Читает одну строку. Enter завершает строку, Backspace стирает символ.
 * Остальные управляющие символы игнорируются. Эхо печатает сам шелл.
 */
static void read_line(char *buf, size_t size) {
    size_t len = 0;
    for (;;) {
        uint8_t c = (uint8_t)console_getc();
        if (c == '\r' || c == '\n') {
            console_putc('\n');
            break;
        }
        if (c == 0x08 || c == 0x7F) {          /* Backspace или Delete */
            if (len > 0) {
                len--;
                console_puts("\b \b");          /* стереть последний символ на экране */
            }
            continue;
        }
        if (c < 0x20 || c > 0x7E) {            /* управляющие и не-ASCII коды пропускаем */
            continue;
        }
        if (len + 1 < size) {                  /* оставляем место под '\0' */
            buf[len] = (char)c;
            len++;
            console_putc((char)c);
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
        console_puts("error: too many arguments\n");
        return;
    }
    if (argc == 0) {
        return;  /* пустая строка: просто новое приглашение */
    }

    const command_t *cmd = commands_find(argv[0]);
    if (cmd == NULL) {
        console_puts(argv[0]);
        console_puts(": command not found (type 'help')\n");
        return;
    }
    cmd->fn(argc, argv);
}

void shell_run(void) {
    char line[LINE_MAX];
    console_puts("plexOS 0.0.0.3. Type 'help' for a list of commands.\n");
    for (;;) {
        print_prompt();
        read_line(line, sizeof line);
        run_line(line);
    }
}
