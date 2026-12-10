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

/* Элемент файловой системы: файл или каталог */
typedef struct node {
    char name[FS_NAME_MAX];
    node_type_t type;
    struct node *parent;       /* каталог, в котором лежит элемент (у корня NULL) */
    struct node *first_child;  /* первый элемент внутри каталога */
    struct node *next;         /* следующий элемент того же каталога */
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

/* Создать корень "/" и стартовые файлы. Вызывать после heap_init. */
void fs_init(void);

node_t *fs_root(void);
node_t *fs_cwd(void);

/* Записать абсолютный путь элемента в buf */
int fs_get_path(const node_t *node, char *buf, size_t size);

/* Найти элемент по пути (абсолютному или относительному). NULL, если его нет. */
node_t *fs_lookup(const char *path);

/* Создать каталог */
int fs_mkdir(const char *path);

/* Создать пустой файл, если его ещё нет */
int fs_touch(const char *path);

/* Записать len байт текста в файл. append = 0 — перезаписать, append = 1 — дописать. */
int fs_write(const char *path, const char *text, size_t len, int append);

/* Удалить файл или пустой каталог */
int fs_remove(const char *path);

/* Сменить текущий каталог */
int fs_chdir(const char *path);

/* Текстовое описание кода ошибки */
const char *fs_strerror(int err);

#endif
