#include <stddef.h>
#include <stdint.h>
#include "commands.h"
#include "console.h"
#include "fs.h"
#include "shell.h"

#define LINE_MAX 256  /* максимальная длина строки, которую можно ввести */
#define ARGS_MAX 16   /* максимум аргументов в одной команде */

/* Приглашение в стиле Windows: C:\plex> */
static void print_prompt(void) {
    char path[FS_PATH_MAX];
    if (fs_get_path(fs_cwd(), path, sizeof path) != FS_OK) {
        path[0] = '?';
        path[1] = '\0';
    }
    console_set_accent(1);
    console_puts(path);
    console_set_accent(0);
    console_puts(">");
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

/* Windows позволяет писать команду без пробела: "cd\" и "cd.." */
static int is_attached_cd(const char *line) {
    return (line[0] == 'c' || line[0] == 'C') &&
           (line[1] == 'd' || line[1] == 'D') &&
           (line[2] == '\\' || line[2] == '.');
}

/* Выполнить команду. Возвращает 0, если команда найдена, и -1, если такой команды нет. */
static int execute(char *line) {
    static char cd_name[] = "cd";
    char *argv[ARGS_MAX];
    int argc;

    if (is_attached_cd(line)) {
        argv[0] = cd_name;
        argv[1] = line + 2;   /* аргумент начинается с '\' или '.' */
        argc = 2;
    } else {
        argc = split_line(line, argv, ARGS_MAX);
        if (argc < 0) {
            console_error("The syntax of the command is incorrect.\n");
            return 0;
        }
        if (argc == 0) {
            return 0;         /* пустая строка */
        }
    }

    const command_t *cmd = commands_find(argv[0]);
    if (cmd == NULL) {
        console_error("'");
        console_error(argv[0]);
        console_error("' is not recognized as an internal or external command,\n");
        console_error("operable program or batch file.\n");
        return -1;
    }
    cmd->fn(argc, argv);
    return 0;
}

/*
 * Выполняет строку. Если в ней есть "> файл" или ">> файл", вывод команды
 * сохраняется в файл: ">" заменяет содержимое, ">>" дописывает в конец.
 */
static void run_line(char *line) {
    char *gt = NULL;
    for (char *p = line; *p != '\0'; p++) {
        if (*p == '>') {
            gt = p;
            break;
        }
    }
    if (gt == NULL) {
        execute(line);
        return;
    }

    int append = 0;
    char *target = gt + 1;
    if (*target == '>') {
        append = 1;
        target++;
    }
    *gt = '\0';                   /* команда заканчивается перед '>' */

    while (*target == ' ') {
        target++;
    }
    if (*target == '\0') {
        console_error("The syntax of the command is incorrect.\n");
        return;
    }
    char *end = target;
    while (*end != '\0' && *end != ' ') {
        end++;
    }
    char *rest = end;
    while (*rest == ' ') {
        rest++;
    }
    if (*rest != '\0') {
        console_error("The syntax of the command is incorrect.\n");
        return;
    }
    *end = '\0';

    console_capture_begin();
    int found = execute(line);
    const char *data = NULL;
    size_t len = 0;
    int overflow = console_capture_end(&data, &len);
    if (found != 0) {
        return;                   /* команды нет: файл не создаём */
    }
    if (overflow) {
        console_error("Not enough storage is available to process this command.\n");
        return;
    }
    int err = fs_write(target, data, len, append);
    if (err != FS_OK) {
        console_error(fs_strerror(err));
        console_error("\n");
    }
}

void shell_run(void) {
    char line[LINE_MAX];
    console_puts("plexOS [Version 0.0.0.4]\n");
    for (;;) {
        print_prompt();
        read_line(line, sizeof line);
        run_line(line);
    }
}
