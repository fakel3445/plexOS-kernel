#include <stddef.h>
#include <stdint.h>
#include "fs.h"
#include "heap.h"
#include "klib.h"

static node_t *root;  /* корень "/" */
static node_t *cwd;   /* текущий каталог */

/* ---------- Внутренние функции ---------- */

/* Создать элемент. Он ещё не привязан к каталогу. */
static node_t *node_alloc(node_type_t type, const char *name) {
    node_t *n = kmalloc(sizeof *n);
    if (n == NULL) {
        return NULL;
    }
    memset(n, 0, sizeof *n);
    memcpy(n->name, name, strlen(name) + 1);
    n->type = type;
    return n;
}

/* Добавить элемент в конец списка каталога dir */
static void link_child(node_t *dir, node_t *child) {
    child->parent = dir;
    child->next = NULL;
    if (dir->first_child == NULL) {
        dir->first_child = child;
        return;
    }
    node_t *last = dir->first_child;
    while (last->next != NULL) {
        last = last->next;
    }
    last->next = child;
}

/* Убрать элемент из списка его каталога. Память здесь не освобождается. */
static void unlink_child(node_t *child) {
    node_t *dir = child->parent;
    if (dir->first_child == child) {
        dir->first_child = child->next;
        return;
    }
    node_t *prev = dir->first_child;
    while (prev != NULL && prev->next != child) {
        prev = prev->next;
    }
    if (prev != NULL) {
        prev->next = child->next;
    }
}

/* Найти элемент с нужным именем внутри каталога */
static node_t *find_child(node_t *dir, const char *name) {
    for (node_t *c = dir->first_child; c != NULL; c = c->next) {
        if (strcmp(c->name, name) == 0) {
            return c;
        }
    }
    return NULL;
}

/* Имя годится, если оно непустое, короче FS_NAME_MAX и не равно "." или ".." */
static int name_is_valid(const char *name) {
    size_t len = strlen(name);
    if (len == 0 || len >= FS_NAME_MAX) {
        return 0;
    }
    if (strcmp(name, ".") == 0 || strcmp(name, "..") == 0) {
        return 0;
    }
    return 1;
}

/*
 * Разбивает путь на родительский каталог и последнее имя.
 * Например, "/home/docs/a.txt" → каталог "/home/docs" и имя "a.txt".
 */
static int split_path(const char *path, node_t **parent_out, char *name) {
    char buf[FS_PATH_MAX];
    size_t len = strlen(path);
    if (len == 0) {
        return FS_ERR_BAD_NAME;
    }
    if (len >= sizeof buf) {
        return FS_ERR_TOO_LONG;
    }
    memcpy(buf, path, len + 1);

    /* Убираем завершающие слеши, но корень "/" оставляем */
    while (len > 1 && buf[len - 1] == '/') {
        buf[--len] = '\0';
    }

    /* Ищем последний слеш. Если слеша нет, last равен len. */
    size_t last = len;
    for (size_t i = 0; i < len; i++) {
        if (buf[i] == '/') {
            last = i;
        }
    }

    const char *base;
    node_t *parent;
    if (last == len) {            /* "имя": в текущем каталоге */
        parent = cwd;
        base = buf;
    } else if (last == 0) {       /* "/имя": в корне */
        parent = root;
        base = buf + 1;
    } else {                      /* "каталог/имя" */
        buf[last] = '\0';
        parent = fs_lookup(buf);
        if (parent == NULL) {
            return FS_ERR_NOT_FOUND;
        }
        if (parent->type != NODE_DIR) {
            return FS_ERR_NOT_DIR;
        }
        base = buf + last + 1;
    }

    if (!name_is_valid(base)) {
        return FS_ERR_BAD_NAME;
    }
    memcpy(name, base, strlen(base) + 1);
    *parent_out = parent;
    return FS_OK;
}

/* Дописать len байт в конец файла, при необходимости увеличив буфер */
static int file_append(node_t *file, const char *text, size_t len) {
    if (len == 0) {
        return FS_OK;
    }
    size_t needed = file->size + len;
    if (needed > file->capacity) {
        size_t new_cap = (file->capacity == 0) ? 64 : file->capacity;
        while (new_cap < needed) {
            new_cap *= 2;  /* увеличиваем вдвое, как динамические массивы в других языках */
        }
        uint8_t *new_data = kmalloc(new_cap);
        if (new_data == NULL) {
            return FS_ERR_NO_MEMORY;
        }
        if (file->size > 0) {
            memcpy(new_data, file->data, file->size);
        }
        kfree(file->data);
        file->data = new_data;
        file->capacity = new_cap;
    }
    memcpy(file->data + file->size, text, len);
    file->size = needed;
    return FS_OK;
}

/* ---------- Публичные функции ---------- */

void fs_init(void) {
    root = node_alloc(NODE_DIR, "/");
    cwd = root;

    /* Стартовые элементы, чтобы было что посмотреть */
    fs_mkdir("/home");
    const char *msg = "Welcome to plexOS!\n";
    fs_write("/home/readme.txt", msg, strlen(msg), 0);
}

node_t *fs_root(void) {
    return root;
}

node_t *fs_cwd(void) {
    return cwd;
}

int fs_get_path(const node_t *node, char *buf, size_t size) {
    if (node->parent == NULL) {  /* это корень */
        if (size < 2) {
            return FS_ERR_TOO_LONG;
        }
        buf[0] = '/';
        buf[1] = '\0';
        return FS_OK;
    }

    /* Собираем путь с конца: каждый элемент дописываем слева вместе с его слешем */
    char tmp[FS_PATH_MAX];
    size_t end = sizeof tmp - 1;
    size_t pos = end;
    tmp[end] = '\0';
    for (const node_t *n = node; n->parent != NULL; n = n->parent) {
        size_t len = strlen(n->name);
        if (pos < len + 1) {
            return FS_ERR_TOO_LONG;
        }
        pos -= len;
        memcpy(&tmp[pos], n->name, len);
        pos -= 1;
        tmp[pos] = '/';
    }

    size_t total = end - pos;  /* длина готовой строки */
    if (total + 1 > size) {
        return FS_ERR_TOO_LONG;
    }
    memcpy(buf, &tmp[pos], total + 1);
    return FS_OK;
}

node_t *fs_lookup(const char *path) {
    node_t *node = (path[0] == '/') ? root : cwd;
    char comp[FS_NAME_MAX];

    for (;;) {
        while (*path == '/') {       /* пропускаем разделители */
            path++;
        }
        if (*path == '\0') {
            break;
        }

        size_t len = 0;
        while (path[len] != '\0' && path[len] != '/') {
            len++;
        }
        if (len >= FS_NAME_MAX) {
            return NULL;
        }
        memcpy(comp, path, len);
        comp[len] = '\0';
        path += len;

        if (node->type != NODE_DIR) {  /* внутри файла искать нельзя */
            return NULL;
        }
        if (strcmp(comp, ".") == 0) {
            continue;
        }
        if (strcmp(comp, "..") == 0) {
            if (node->parent != NULL) {
                node = node->parent;
            }
            continue;
        }
        node = find_child(node, comp);
        if (node == NULL) {
            return NULL;
        }
    }
    return node;
}

int fs_mkdir(const char *path) {
    node_t *parent;
    char name[FS_NAME_MAX];
    int err = split_path(path, &parent, name);
    if (err != FS_OK) {
        return err;
    }
    if (find_child(parent, name) != NULL) {
        return FS_ERR_EXISTS;
    }
    node_t *dir = node_alloc(NODE_DIR, name);
    if (dir == NULL) {
        return FS_ERR_NO_MEMORY;
    }
    link_child(parent, dir);
    return FS_OK;
}

int fs_touch(const char *path) {
    node_t *parent;
    char name[FS_NAME_MAX];
    int err = split_path(path, &parent, name);
    if (err != FS_OK) {
        return err;
    }
    if (find_child(parent, name) != NULL) {
        return FS_OK;  /* такой элемент уже есть: ничего не меняем */
    }
    node_t *file = node_alloc(NODE_FILE, name);
    if (file == NULL) {
        return FS_ERR_NO_MEMORY;
    }
    link_child(parent, file);
    return FS_OK;
}

int fs_write(const char *path, const char *text, size_t len, int append) {
    node_t *parent;
    char name[FS_NAME_MAX];
    int err = split_path(path, &parent, name);
    if (err != FS_OK) {
        return err;
    }

    node_t *file = find_child(parent, name);
    if (file == NULL) {
        file = node_alloc(NODE_FILE, name);
        if (file == NULL) {
            return FS_ERR_NO_MEMORY;
        }
        link_child(parent, file);
    } else if (file->type != NODE_FILE) {
        return FS_ERR_IS_DIR;
    }

    if (!append) {
        file->size = 0;  /* перезапись: старое содержимое отбрасываем */
    }
    return file_append(file, text, len);
}

int fs_remove(const char *path) {
    node_t *parent;
    char name[FS_NAME_MAX];
    int err = split_path(path, &parent, name);
    if (err != FS_OK) {
        return err;
    }

    node_t *node = find_child(parent, name);
    if (node == NULL) {
        return FS_ERR_NOT_FOUND;
    }
    if (node->type == NODE_DIR && node->first_child != NULL) {
        return FS_ERR_NOT_EMPTY;
    }
    if (node == cwd) {
        cwd = node->parent;  /* нельзя оставаться в удалённом каталоге */
    }
    unlink_child(node);
    kfree(node->data);
    kfree(node);
    return FS_OK;
}

int fs_chdir(const char *path) {
    node_t *node = fs_lookup(path);
    if (node == NULL) {
        return FS_ERR_NOT_FOUND;
    }
    if (node->type != NODE_DIR) {
        return FS_ERR_NOT_DIR;
    }
    cwd = node;
    return FS_OK;
}

const char *fs_strerror(int err) {
    switch (err) {
    case FS_OK:            return "ok";
    case FS_ERR_NOT_FOUND: return "no such file or directory";
    case FS_ERR_EXISTS:    return "already exists";
    case FS_ERR_NOT_DIR:   return "not a directory";
    case FS_ERR_IS_DIR:    return "is a directory";
    case FS_ERR_NOT_EMPTY: return "directory not empty";
    case FS_ERR_BAD_NAME:  return "invalid name";
    case FS_ERR_NO_MEMORY: return "out of memory";
    case FS_ERR_TOO_LONG:  return "path too long";
    default:               return "unknown error";
    }
}
