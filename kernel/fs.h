#ifndef FS_H
#define FS_H

#include <stddef.h>
#include <stdint.h>

#define FS_NAME_MAX 32   /* длина имени вместе с '\0' */
#define FS_PATH_MAX 256  /* длина пути вместе с '\0' */

typedef enum {
    NODE_FILE,
    NODE_DIR
} node_type_t;

/* Элемент файловой системы: файл или папка */
typedef struct node {
    char name[FS_NAME_MAX];
    node_type_t type;
    struct node *parent;       /* папка, в которой лежит элемент (у корня NULL) */
    struct node *first_child;  /* первый элемент папки, элементы идут по алфавиту */
    struct node *next;         /* следующий элемент той же папки */
    uint8_t *data;             /* содержимое файла */
    size_t size;               /* сколько байт содержимого занято */
    size_t capacity;           /* сколько байт выделено под содержимое */
} node_t;

/* Коды результата: FS_OK = 0, остальные значения отрицательные */
enum {
    FS_OK = 0,
    FS_ERR_NOT_FOUND = -1,
    FS_ERR_EXISTS = -2,
    FS_ERR_NOT_DIR = -3,
    FS_ERR_IS_DIR = -4,
    FS_ERR_NOT_EMPTY = -5,
    FS_ERR_BAD_NAME = -6,
    FS_ERR_NO_MEMORY = -7,
    FS_ERR_TOO_LONG = -8
};

/* Создать диск C: с папками plex (системные файлы) и Programs (программы). Вызывать после heap_init. */
void fs_init(void);

node_t *fs_root(void);
node_t *fs_cwd(void);

/* Записать путь элемента, например C:\plex, в buf */
int fs_get_path(const node_t *node, char *buf, size_t size);

/*
 * Найти элемент по пути. Понимаются C:\..., \..., относительные пути,
 * разделители '\' и '/', а также "." и "..". Регистр букв не важен.
 * Возвращает NULL, если элемента нет.
 */
node_t *fs_lookup(const char *path);

/* Создать папку (MD) */
int fs_mkdir(const char *path);

/*
 * Записать len байт в файл. Файл создаётся, если его нет.
 * append = 0 — заменить содержимое, append = 1 — дописать в конец.
 */
int fs_write(const char *path, const char *text, size_t len, int append);

/* Удалить файл (DEL) и удалить пустую папку (RD) */
int fs_remove_file(const char *path);
int fs_remove_dir(const char *path);

/* Переименовать файл или папку в той же папке (REN). newname — только имя, без пути. */
int fs_rename(const char *path, const char *newname);

/* Переместить файл или папку (MOVE). Если dst — существующая папка, элемент кладётся в неё. */
int fs_move(const char *src, const char *dst);

/* Скопировать файл (COPY). Если dst — существующая папка, копия получает то же имя. */
int fs_copy(const char *src, const char *dst);

/* Сменить текущую папку (CD) */
int fs_chdir(const char *path);

/* Текст ошибки в стиле командной строки Windows */
const char *fs_strerror(int err);

#endif
