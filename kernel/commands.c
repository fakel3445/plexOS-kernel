#include <stddef.h>
#include <stdint.h>
#include "commands.h"
#include "fs.h"
#include "heap.h"
#include "klib.h"
#include "serial.h"

#define TEXT_MAX 256  /* размер буфера для текста из командной строки */

/* Прототипы команд: таблица ниже ссылается на них, поэтому объявляем заранее */
static void cmd_help(int argc, char **argv);
static void cmd_echo(int argc, char **argv);
static void cmd_clear(int argc, char **argv);
static void cmd_pwd(int argc, char **argv);
static void cmd_ls(int argc, char **argv);
static void cmd_cd(int argc, char **argv);
static void cmd_mkdir(int argc, char **argv);
static void cmd_touch(int argc, char **argv);
static void cmd_write(int argc, char **argv);
static void cmd_append(int argc, char **argv);
static void cmd_cat(int argc, char **argv);
static void cmd_rm(int argc, char **argv);
static void cmd_mem(int argc, char **argv);
static void cmd_halt(int argc, char **argv);

/*
 * Таблица команд. Чтобы добавить новую команду, напишите функцию
 * и добавьте сюда строку. Последняя запись с name == NULL отмечает конец.
 */
static const command_t command_table[] = {
    { "help",   "help",                "show this list",               cmd_help   },
    { "echo",   "echo TEXT...",        "print text",                   cmd_echo   },
    { "clear",  "clear",               "clear the screen",             cmd_clear  },
    { "pwd",    "pwd",                 "print current directory",      cmd_pwd    },
    { "ls",     "ls [PATH]",           "list directory contents",      cmd_ls     },
    { "cd",     "cd [PATH]",           "change directory",             cmd_cd     },
    { "mkdir",  "mkdir PATH",          "create a directory",           cmd_mkdir  },
    { "touch",  "touch PATH",          "create an empty file",         cmd_touch  },
    { "write",  "write PATH TEXT...",  "overwrite a file with a line", cmd_write  },
    { "append", "append PATH TEXT...", "add a line to a file",         cmd_append },
    { "cat",    "cat PATH",            "print file contents",          cmd_cat    },
    { "rm",     "rm PATH",             "remove a file or empty dir",   cmd_rm     },
    { "mem",    "mem",                 "show heap usage",              cmd_mem    },
    { "halt",   "halt",                "stop the machine",             cmd_halt   },
    { NULL, NULL, NULL, NULL }
};

/* ---------- Вспомогательные функции ---------- */

/* Склеить аргументы argv[first..argc) через один пробел в строку out */
static void join_args(int first, int argc, char **argv, char *out, size_t size) {
    size_t pos = 0;
    out[0] = '\0';
    for (int i = first; i < argc; i++) {
        size_t sep = (i > first) ? 1 : 0;
        size_t len = strlen(argv[i]);
        if (pos + sep + len + 1 > size) {
            break;  /* не помещается: обрезаем */
        }
        if (sep) {
            out[pos] = ' ';
            pos++;
        }
        memcpy(out + pos, argv[i], len);
        pos += len;
        out[pos] = '\0';
    }
}

/* Напечатать подсказку по синтаксису команды */
static void print_usage(const char *name) {
    const command_t *cmd = commands_find(name);
    serial_puts("usage: ");
    serial_puts(cmd != NULL ? cmd->usage : name);
    serial_puts("\n");
}

/* Напечатать ошибку в формате "команда: аргумент: описание" */
static void print_error(const char *cmd, const char *arg, int err) {
    serial_puts(cmd);
    serial_puts(": ");
    serial_puts(arg);
    serial_puts(": ");
    serial_puts(fs_strerror(err));
    serial_puts("\n");
}

const command_t *commands_find(const char *name) {
    for (const command_t *c = command_table; c->name != NULL; c++) {
        if (strcmp(c->name, name) == 0) {
            return c;
        }
    }
    return NULL;
}

/* Общая часть write и append: текст записывается строкой с переводом строки в конце */
static void write_text(const char *cmd, int argc, char **argv, int append) {
    if (argc < 2) {
        print_usage(cmd);
        return;
    }
    char text[TEXT_MAX];
    size_t len = 0;
    text[0] = '\0';
    if (argc >= 3) {
        join_args(2, argc, argv, text, sizeof text - 1);  /* оставляем место под '\n' */
        len = strlen(text);
        text[len] = '\n';
        len++;
    }
    int err = fs_write(argv[1], text, len, append);
    if (err != FS_OK) {
        print_error(cmd, argv[1], err);
    }
}

/* ---------- Команды ---------- */

static void cmd_help(int argc, char **argv) {
    (void)argc;
    (void)argv;
    for (const command_t *c = command_table; c->name != NULL; c++) {
        serial_puts("  ");
        serial_puts(c->usage);
        for (size_t n = strlen(c->usage); n < 24; n++) {
            serial_putc(' ');
        }
        serial_puts(c->help);
        serial_puts("\n");
    }
}

static void cmd_echo(int argc, char **argv) {
    char text[TEXT_MAX];
    join_args(1, argc, argv, text, sizeof text);
    serial_puts(text);
    serial_puts("\n");
}

static void cmd_clear(int argc, char **argv) {
    (void)argc;
    (void)argv;
    serial_puts("\x1b[2J\x1b[H");  /* ANSI: очистить экран и поставить курсор в начало */
}

static void cmd_pwd(int argc, char **argv) {
    (void)argc;
    (void)argv;
    char path[FS_PATH_MAX];
    int err = fs_get_path(fs_cwd(), path, sizeof path);
    if (err != FS_OK) {
        serial_puts(fs_strerror(err));
        serial_puts("\n");
        return;
    }
    serial_puts(path);
    serial_puts("\n");
}

static void cmd_ls(int argc, char **argv) {
    node_t *dir = fs_cwd();
    if (argc >= 2) {
        dir = fs_lookup(argv[1]);
        if (dir == NULL) {
            print_error("ls", argv[1], FS_ERR_NOT_FOUND);
            return;
        }
    }
    if (dir->type == NODE_FILE) {
        serial_puts(dir->name);
        serial_puts("\n");
        return;
    }
    for (const node_t *c = dir->first_child; c != NULL; c = c->next) {
        serial_puts(c->name);
        if (c->type == NODE_DIR) {
            serial_putc('/');
        }
        serial_puts("\n");
    }
}

static void cmd_cd(int argc, char **argv) {
    const char *target = (argc >= 2) ? argv[1] : "/";
    int err = fs_chdir(target);
    if (err != FS_OK) {
        print_error("cd", target, err);
    }
}

static void cmd_mkdir(int argc, char **argv) {
    if (argc < 2) {
        print_usage("mkdir");
        return;
    }
    int err = fs_mkdir(argv[1]);
    if (err != FS_OK) {
        print_error("mkdir", argv[1], err);
    }
}

static void cmd_touch(int argc, char **argv) {
    if (argc < 2) {
        print_usage("touch");
        return;
    }
    int err = fs_touch(argv[1]);
    if (err != FS_OK) {
        print_error("touch", argv[1], err);
    }
}

static void cmd_write(int argc, char **argv) {
    write_text("write", argc, argv, 0);
}

static void cmd_append(int argc, char **argv) {
    write_text("append", argc, argv, 1);
}

static void cmd_cat(int argc, char **argv) {
    if (argc < 2) {
        print_usage("cat");
        return;
    }
    node_t *file = fs_lookup(argv[1]);
    if (file == NULL) {
        print_error("cat", argv[1], FS_ERR_NOT_FOUND);
        return;
    }
    if (file->type == NODE_DIR) {
        print_error("cat", argv[1], FS_ERR_IS_DIR);
        return;
    }
    for (size_t i = 0; i < file->size; i++) {
        serial_putc((char)file->data[i]);
    }
    if (file->size == 0 || file->data[file->size - 1] != '\n') {
        serial_puts("\n");
    }
}

static void cmd_rm(int argc, char **argv) {
    if (argc < 2) {
        print_usage("rm");
        return;
    }
    int err = fs_remove(argv[1]);
    if (err != FS_OK) {
        print_error("rm", argv[1], err);
    }
}

static void cmd_mem(int argc, char **argv) {
    (void)argc;
    (void)argv;
    heap_stats_t s;
    heap_stats(&s);
    serial_puts("heap total: ");
    serial_put_dec(s.total);
    serial_puts(" bytes\nused:       ");
    serial_put_dec(s.used);
    serial_puts(" bytes\nfree:       ");
    serial_put_dec(s.free);
    serial_puts(" bytes\nblocks:     ");
    serial_put_dec(s.blocks);
    serial_puts("\n");
}

static void cmd_halt(int argc, char **argv) {
    (void)argc;
    (void)argv;
    serial_puts("System halted. Close the QEMU window to exit.\n");
    for (;;) {
        __asm__ volatile ("cli; hlt");
    }
}
