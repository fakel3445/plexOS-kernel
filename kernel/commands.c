#include <stddef.h>
#include <stdint.h>
#include "commands.h"
#include "console.h"
#include "fs.h"
#include "heap.h"
#include "klib.h"

#define TEXT_MAX 256  /* буфер для текста команды ECHO */

/* Прототипы: таблица команд ниже ссылается на эти функции */
static void cmd_help(int argc, char **argv);
static void cmd_cd(int argc, char **argv);
static void cmd_dir(int argc, char **argv);
static void cmd_tree(int argc, char **argv);
static void cmd_md(int argc, char **argv);
static void cmd_rd(int argc, char **argv);
static void cmd_del(int argc, char **argv);
static void cmd_type(int argc, char **argv);
static void cmd_copy(int argc, char **argv);
static void cmd_move(int argc, char **argv);
static void cmd_ren(int argc, char **argv);
static void cmd_echo(int argc, char **argv);
static void cmd_cls(int argc, char **argv);
static void cmd_ver(int argc, char **argv);
static void cmd_mem(int argc, char **argv);
static void cmd_exit(int argc, char **argv);

/*
 * Таблица команд. Регистр букв не важен.
 * Чтобы добавить команду, напишите функцию и добавьте строку сюда.
 * Последняя запись с name == NULL отмечает конец таблицы.
 */
static const command_t command_table[] = {
    { "HELP",  "HELP [command]",     "Provides help information for plexOS commands.",     cmd_help },
    { "CD",    "CD [path]",          "Displays or changes the current folder.",           cmd_cd    },
    { "DIR",   "DIR [path]",         "Displays the files and folders in a folder.",       cmd_dir   },
    { "TREE",  "TREE [path]",        "Displays the folder structure of a path.",          cmd_tree  },
    { "MD",    "MD path",            "Creates a folder.",                                 cmd_md    },
    { "RD",    "RD path",            "Removes an empty folder.",                          cmd_rd    },
    { "DEL",   "DEL path",           "Deletes a file.",                                   cmd_del   },
    { "TYPE",  "TYPE path",          "Displays the contents of a text file.",             cmd_type  },
    { "COPY",  "COPY source target", "Copies a file.",                                    cmd_copy  },
    { "MOVE",  "MOVE source target", "Moves a file or a folder.",                          cmd_move  },
    { "REN",   "REN path newname",   "Renames a file or a folder.",                       cmd_ren   },
    { "ECHO",  "ECHO [text]",        "Displays text. Use > or >> to save it to a file.",  cmd_echo  },
    { "CLS",   "CLS",                "Clears the screen.",                                cmd_cls   },
    { "VER",   "VER",                "Displays the plexOS version.",                      cmd_ver   },
    { "MEM",   "MEM",                "Shows how much kernel memory is in use.",           cmd_mem   },
    { "EXIT",  "EXIT",               "Stops plexOS.",                                     cmd_exit  },
    { NULL, NULL, NULL, NULL }
};

/* ---------- Вспомогательные функции ---------- */

/* Сообщение об ошибке. Печатается на экране, даже если вывод команды перенаправлен в файл. */
static void fail(const char *msg) {
    console_error(msg);
    console_error("\n");
}

/* Склеить аргументы argv[first..argc) через один пробел */
static void join_args(int first, int argc, char **argv, char *out, size_t size) {
    size_t pos = 0;
    out[0] = '\0';
    for (int i = first; i < argc; i++) {
        size_t sep = (i > first) ? 1 : 0;
        size_t len = strlen(argv[i]);
        if (pos + sep + len + 1 > size) {
            break;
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

/* Напечатать число, прижав его к правому краю поля шириной width */
static void print_right(uint64_t value, int width) {
    char buf[20];
    int len = 0;
    do {
        buf[len] = (char)('0' + value % 10);
        len++;
        value /= 10;
    } while (value != 0);
    for (int i = len; i < width; i++) {
        console_putc(' ');
    }
    while (len > 0) {
        len--;
        console_putc(buf[len]);
    }
}

/* Строка списка DIR: для папки — метка <DIR>, для файла — размер, затем имя */
static void print_entry(const node_t *n) {
    if (n->type == NODE_DIR) {
        console_puts("<DIR>          ");   /* 15 символов, как число шириной 14 и пробел */
    } else {
        print_right(n->size, 14);
        console_putc(' ');
    }
    console_puts(n->name);
    console_puts("\n");
}

/* Рекурсивный вывод дерева папок. prefix — отступы для текущего уровня. */
static void tree_walk(const node_t *dir, char *prefix, int depth) {
    for (const node_t *c = dir->first_child; c != NULL; c = c->next) {
        if (c->type != NODE_DIR) {
            continue;  /* как в Windows: без ключа /F показываем только папки */
        }
        int last = 1;  /* является ли эта папка последней среди папок того же уровня */
        for (const node_t *s = c->next; s != NULL; s = s->next) {
            if (s->type == NODE_DIR) {
                last = 0;
                break;
            }
        }
        console_puts(prefix);
        console_puts(last ? "\\---" : "+---");
        console_puts(c->name);
        console_puts("\n");

        if (depth < 8) {
            size_t plen = strlen(prefix);
            memcpy(prefix + plen, last ? "    " : "|   ", 4);
            prefix[plen + 4] = '\0';
            tree_walk(c, prefix, depth + 1);
            prefix[plen] = '\0';
        }
    }
}

const command_t *commands_find(const char *name) {
    for (const command_t *c = command_table; c->name != NULL; c++) {
        if (strcmp_nocase(c->name, name) == 0) {
            return c;
        }
    }
    return NULL;
}

/* ---------- Команды ---------- */

static void cmd_help(int argc, char **argv) {
    if (argc >= 2) {
        const command_t *c = commands_find(argv[1]);
        if (c == NULL) {
            fail("This command is not supported by the help utility.");
            return;
        }
        console_puts(c->usage);
        console_puts("\n    ");
        console_puts(c->help);
        console_puts("\n");
        return;
    }
    console_puts("For more information on a specific command, type HELP command-name\n");
    for (const command_t *c = command_table; c->name != NULL; c++) {
        console_puts(c->name);
        for (size_t n = strlen(c->name); n < 10; n++) {
            console_putc(' ');
        }
        console_puts(c->help);
        console_puts("\n");
    }
}

static void cmd_cd(int argc, char **argv) {
    if (argc < 2) {
        char path[FS_PATH_MAX];
        if (fs_get_path(fs_cwd(), path, sizeof path) == FS_OK) {
            console_puts(path);
            console_puts("\n");
        }
        return;
    }
    int err = fs_chdir(argv[1]);
    if (err == FS_ERR_NOT_FOUND) {
        fail("The system cannot find the path specified.");
    } else if (err != FS_OK) {
        fail(fs_strerror(err));
    }
}

static void cmd_dir(int argc, char **argv) {
    node_t *dir = fs_cwd();
    node_t *only = NULL;  /* если указан файл, показываем только его */
    if (argc >= 2) {
        node_t *target = fs_lookup(argv[1]);
        if (target == NULL) {
            fail("File Not Found");
            return;
        }
        if (target->type == NODE_DIR) {
            dir = target;
        } else {
            only = target;
            dir = target->parent;
        }
    }

    char path[FS_PATH_MAX];
    fs_get_path(dir, path, sizeof path);
    console_puts(" Volume in drive C is PLEX\n\n Directory of ");
    console_puts(path);
    console_puts("\n\n");

    if (only == NULL) {
        console_puts("<DIR>          .\n");
        console_puts("<DIR>          ..\n");
    }

    uint32_t files = 0;
    uint32_t dirs = 0;
    uint64_t bytes = 0;
    for (const node_t *c = dir->first_child; c != NULL; c = c->next) {
        if (only != NULL && c != only) {
            continue;
        }
        print_entry(c);
        if (c->type == NODE_DIR) {
            dirs++;
        } else {
            files++;
            bytes += c->size;
        }
    }
    print_right(files, 15);
    console_puts(" File(s) ");
    print_right(bytes, 14);
    console_puts(" bytes\n");
    print_right(dirs, 15);
    console_puts(" Dir(s)\n");
}

static void cmd_tree(int argc, char **argv) {
    node_t *dir = fs_cwd();
    if (argc >= 2) {
        dir = fs_lookup(argv[1]);
        if (dir == NULL || dir->type != NODE_DIR) {
            fail("The system cannot find the path specified.");
            return;
        }
    }
    char path[FS_PATH_MAX];
    fs_get_path(dir, path, sizeof path);
    console_puts("Folder PATH listing for volume PLEX\n");
    console_puts(path);
    console_puts("\n");

    char prefix[64];
    prefix[0] = '\0';
    tree_walk(dir, prefix, 0);
}

static void cmd_md(int argc, char **argv) {
    if (argc < 2) {
        fail("The syntax of the command is incorrect.");
        return;
    }
    int err = fs_mkdir(argv[1]);
    if (err == FS_ERR_EXISTS) {
        console_error("A subdirectory or file ");
        console_error(argv[1]);
        fail(" already exists.");
    } else if (err == FS_ERR_NOT_FOUND) {
        fail("The system cannot find the path specified.");
    } else if (err != FS_OK) {
        fail(fs_strerror(err));
    }
}

static void cmd_rd(int argc, char **argv) {
    if (argc < 2) {
        fail("The syntax of the command is incorrect.");
        return;
    }
    int err = fs_remove_dir(argv[1]);
    if (err == FS_ERR_NOT_FOUND) {
        fail("The system cannot find the path specified.");
    } else if (err == FS_ERR_NOT_DIR) {
        fail("The directory name is invalid.");
    } else if (err != FS_OK) {
        fail(fs_strerror(err));
    }
}

static void cmd_del(int argc, char **argv) {
    if (argc < 2) {
        fail("The syntax of the command is incorrect.");
        return;
    }
    int err = fs_remove_file(argv[1]);
    if (err == FS_ERR_NOT_FOUND) {
        console_error("Could Not Find ");
        fail(argv[1]);
    } else if (err != FS_OK) {
        fail(fs_strerror(err));
    }
}

static void cmd_type(int argc, char **argv) {
    if (argc < 2) {
        fail("The syntax of the command is incorrect.");
        return;
    }
    if (strcmp_nocase(argv[1], "nul") == 0) {
        return;  /* NUL — пустое устройство: TYPE NUL ничего не выводит */
    }
    node_t *file = fs_lookup(argv[1]);
    if (file == NULL) {
        fail("The system cannot find the file specified.");
        return;
    }
    if (file->type == NODE_DIR) {
        fail("Access is denied.");
        return;
    }
    for (size_t i = 0; i < file->size; i++) {
        console_putc((char)file->data[i]);
    }
    if (file->size > 0 && file->data[file->size - 1] != '\n') {
        console_puts("\n");
    }
}

static void cmd_copy(int argc, char **argv) {
    if (argc < 3) {
        fail("The syntax of the command is incorrect.");
        return;
    }
    int err = fs_copy(argv[1], argv[2]);
    if (err == FS_OK) {
        console_puts("        1 file(s) copied.\n");
    } else if (err == FS_ERR_NOT_FOUND) {
        fail("The system cannot find the file specified.");
    } else {
        fail(fs_strerror(err));
    }
}

static void cmd_move(int argc, char **argv) {
    if (argc < 3) {
        fail("The syntax of the command is incorrect.");
        return;
    }
    node_t *src = fs_lookup(argv[1]);
    int is_dir = (src != NULL && src->type == NODE_DIR);
    int err = fs_move(argv[1], argv[2]);
    if (err == FS_OK) {
        console_puts(is_dir ? "        1 dir(s) moved.\n" : "        1 file(s) moved.\n");
    } else if (err == FS_ERR_NOT_FOUND) {
        fail("The system cannot find the file specified.");
    } else {
        fail(fs_strerror(err));
    }
}

static void cmd_ren(int argc, char **argv) {
    if (argc < 3) {
        fail("The syntax of the command is incorrect.");
        return;
    }
    int err = fs_rename(argv[1], argv[2]);
    if (err == FS_ERR_NOT_FOUND) {
        fail("The system cannot find the file specified.");
    } else if (err == FS_ERR_EXISTS) {
        fail("A duplicate file name exists, or the file cannot be found.");
    } else if (err != FS_OK) {
        fail(fs_strerror(err));
    }
}

static void cmd_echo(int argc, char **argv) {
    if (argc < 2) {
        console_puts("ECHO is on.\n");
        return;
    }
    char text[TEXT_MAX];
    join_args(1, argc, argv, text, sizeof text);
    console_puts(text);
    console_puts("\n");
}

static void cmd_cls(int argc, char **argv) {
    (void)argc;
    (void)argv;
    console_clear();
}

static void cmd_ver(int argc, char **argv) {
    (void)argc;
    (void)argv;
    console_puts("plexOS [Version 0.1]\n");
}

static void cmd_mem(int argc, char **argv) {
    (void)argc;
    (void)argv;
    heap_stats_t s;
    heap_stats(&s);
    console_puts("Kernel heap total: ");
    console_put_dec(s.total);
    console_puts(" bytes\nUsed:              ");
    console_put_dec(s.used);
    console_puts(" bytes\nFree:              ");
    console_put_dec(s.free);
    console_puts(" bytes\nBlocks:            ");
    console_put_dec(s.blocks);
    console_puts("\n");
}

static void cmd_exit(int argc, char **argv) {
    (void)argc;
    (void)argv;
    console_puts("plexOS is stopping. Close the QEMU window to exit.\n");
    for (;;) {
        __asm__ volatile ("cli; hlt");
    }
}
