#include <stddef.h>
#include <stdint.h>
#include "fs.h"
#include "heap.h"
#include "klib.h"

static node_t *root;  /* корень диска C: */
static node_t *cwd;   /* текущая папка */

/* ---------- Разбор путей ---------- */

/* Разделители пути: допускаются и '\', и '/' */
static int is_sep(char c) {
    return c == '\\' || c == '/';
}

/* Путь начинается с буквы диска "C:" (регистр буквы не важен) */
static int has_drive(const char *p) {
    return (p[0] == 'C' || p[0] == 'c') && p[1] == ':';
}

/*
 * Имя годится, если оно непустое, короче FS_NAME_MAX, не "." и не ".."
 * и в нём нет символов, которые нельзя использовать в именах.
 */
static int name_is_valid(const char *name) {
    size_t len = strlen(name);
    if (len == 0 || len >= FS_NAME_MAX) {
        return 0;
    }
    if (strcmp(name, ".") == 0 || strcmp(name, "..") == 0) {
        return 0;
    }
    const char *forbidden = "<>:\"/\\|?*";
    for (const char *p = name; *p != '\0'; p++) {
        if ((unsigned char)*p < 0x20) {
            return 0;
        }
        for (const char *f = forbidden; *f != '\0'; f++) {
            if (*p == *f) {
                return 0;
            }
        }
    }
    return 1;
}

/* ---------- Внутренние функции ---------- */

/* Создать элемент. Он ещё не привязан к папке. */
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

/* Освободить элемент вместе с содержимым. Элемент должен быть уже убран из папки. */
static void free_node(node_t *n) {
    kfree(n->data);
    kfree(n);
}

/* Добавить элемент в папку dir. Список остаётся отсортированным по имени без учёта регистра. */
static void link_child(node_t *dir, node_t *child) {
    node_t **pos = &dir->first_child;
    while (*pos != NULL && strcmp_nocase((*pos)->name, child->name) < 0) {
        pos = &(*pos)->next;
    }
    child->parent = dir;
    child->next = *pos;
    *pos = child;
}

/* Убрать элемент из списка его папки. Память здесь не освобождается. */
static void unlink_child(node_t *child) {
    node_t **pos = &child->parent->first_child;
    while (*pos != NULL && *pos != child) {
        pos = &(*pos)->next;
    }
    if (*pos == child) {
        *pos = child->next;
    }
    child->next = NULL;
}

/* Найти элемент с нужным именем внутри папки (без учёта регистра) */
static node_t *find_child(node_t *dir, const char *name) {
    for (node_t *c = dir->first_child; c != NULL; c = c->next) {
        if (strcmp_nocase(c->name, name) == 0) {
            return c;
        }
    }
    return NULL;
}

/*
 * Разбивает путь на папку-родителя и последнее имя:
 * "C:\plex\readme.txt" → папка "C:\plex" и имя "readme.txt".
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

    /* Путь без буквы диска начинается с 0, путь с "C:" — с 2 */
    size_t start = has_drive(buf) ? 2 : 0;

    /* Убираем завершающие разделители, но корень оставляем */
    while (len > start + 1 && is_sep(buf[len - 1])) {
        len--;
        buf[len] = '\0';
    }

    /* Ищем последний разделитель. Если его нет, last равен len. */
    size_t last = len;
    for (size_t i = start; i < len; i++) {
        if (is_sep(buf[i])) {
            last = i;
        }
    }

    const char *base;
    node_t *parent;
    if (last == len) {
        if (start == 2) {          /* "C:имя": от корня диска */
            parent = root;
            base = buf + 2;
        } else {                   /* "имя": из текущей папки */
            parent = cwd;
            base = buf;
        }
    } else if (last == start) {    /* "\имя" или "C:\имя": от корня */
        parent = root;
        base = buf + last + 1;
    } else {                       /* "папка\имя" */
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
            new_cap *= 2;  /* увеличиваем вдвое, как динамические массивы */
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
    root = node_alloc(NODE_DIR, "C:");
    cwd = root;

    fs_mkdir("C:\\plex");       /* системные файлы plexOS */
    fs_mkdir("C:\\Programs");   /* программы */

    const char *msg = "plexOS system files.\n";
    fs_write("C:\\plex\\readme.txt", msg, strlen(msg), 0);
}

node_t *fs_root(void) {
    return root;
}

node_t *fs_cwd(void) {
    return cwd;
}

int fs_get_path(const node_t *node, char *buf, size_t size) {
    char tmp[FS_PATH_MAX];
    size_t end = sizeof tmp - 1;
    size_t pos = end;
    tmp[end] = '\0';

    /* От элемента к корню: перед каждым именем ставим разделитель */
    for (const node_t *n = node; n->parent != NULL; n = n->parent) {
        size_t len = strlen(n->name);
        if (pos < len + 1) {
            return FS_ERR_TOO_LONG;
        }
        pos -= len;
        memcpy(&tmp[pos], n->name, len);
        pos--;
        tmp[pos] = '\\';
    }
    if (pos == end) {              /* это корень: путь состоит только из разделителя */
        pos--;
        tmp[pos] = '\\';
    }
    if (pos < 2) {
        return FS_ERR_TOO_LONG;
    }
    pos -= 2;                      /* перед путём ставим букву диска */
    tmp[pos] = 'C';
    tmp[pos + 1] = ':';

    size_t total = end - pos;
    if (total + 1 > size) {
        return FS_ERR_TOO_LONG;
    }
    memcpy(buf, &tmp[pos], total + 1);
    return FS_OK;
}

node_t *fs_lookup(const char *path) {
    node_t *node = cwd;
    if (has_drive(path)) {         /* "C:..." — путь от корня диска */
        node = root;
        path += 2;
    }
    if (is_sep(*path)) {           /* "\..." — путь от корня */
        node = root;
    }

    char comp[FS_NAME_MAX];
    for (;;) {
        while (is_sep(*path)) {    /* пропускаем разделители */
            path++;
        }
        if (*path == '\0') {
            break;
        }

        size_t len = 0;
        while (path[len] != '\0' && !is_sep(path[len])) {
            len++;
        }
        if (len >= FS_NAME_MAX) {
            return NULL;
        }
        memcpy(comp, path, len);
        comp[len] = '\0';
        path += len;

        if (node->type != NODE_DIR) {   /* внутри файла искать нельзя */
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

int fs_remove_file(const char *path) {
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
    if (node->type == NODE_DIR) {
        return FS_ERR_IS_DIR;
    }
    unlink_child(node);
    free_node(node);
    return FS_OK;
}

int fs_remove_dir(const char *path) {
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
    if (node->type != NODE_DIR) {
        return FS_ERR_NOT_DIR;
    }
    if (node->first_child != NULL) {
        return FS_ERR_NOT_EMPTY;
    }
    if (node == cwd) {
        cwd = node->parent;        /* нельзя оставаться в удалённой папке */
    }
    unlink_child(node);
    free_node(node);
    return FS_OK;
}

int fs_rename(const char *path, const char *newname) {
    node_t *node = fs_lookup(path);
    if (node == NULL) {
        return FS_ERR_NOT_FOUND;
    }
    if (node == root) {
        return FS_ERR_BAD_NAME;
    }
    if (!name_is_valid(newname)) {
        return FS_ERR_BAD_NAME;
    }
    node_t *other = find_child(node->parent, newname);
    if (other != NULL && other != node) {
        return FS_ERR_EXISTS;
    }
    unlink_child(node);
    memcpy(node->name, newname, strlen(newname) + 1);
    link_child(node->parent, node);
    return FS_OK;
}

int fs_move(const char *src, const char *dst) {
    node_t *node = fs_lookup(src);
    if (node == NULL) {
        return FS_ERR_NOT_FOUND;
    }
    if (node == root) {
        return FS_ERR_BAD_NAME;
    }

    node_t *target = fs_lookup(dst);
    node_t *new_parent;
    char new_name[FS_NAME_MAX];
    if (target != NULL && target->type == NODE_DIR) {
        new_parent = target;
        memcpy(new_name, node->name, strlen(node->name) + 1);
    } else {
        int err = split_path(dst, &new_parent, new_name);
        if (err != FS_OK) {
            return err;
        }
    }

    /* Папку нельзя переместить внутрь неё самой */
    for (node_t *p = new_parent; p != NULL; p = p->parent) {
        if (p == node) {
            return FS_ERR_BAD_NAME;
        }
    }

    node_t *clash = find_child(new_parent, new_name);
    if (clash != NULL && clash != node) {
        return FS_ERR_EXISTS;
    }

    unlink_child(node);
    memcpy(node->name, new_name, strlen(new_name) + 1);
    link_child(new_parent, node);
    return FS_OK;
}

int fs_copy(const char *src, const char *dst) {
    node_t *from = fs_lookup(src);
    if (from == NULL) {
        return FS_ERR_NOT_FOUND;
    }
    if (from->type != NODE_FILE) {
        return FS_ERR_IS_DIR;
    }

    node_t *target = fs_lookup(dst);
    node_t *to_parent;
    char to_name[FS_NAME_MAX];
    if (target != NULL && target->type == NODE_DIR) {
        to_parent = target;
        memcpy(to_name, from->name, strlen(from->name) + 1);
    } else {
        int err = split_path(dst, &to_parent, to_name);
        if (err != FS_OK) {
            return err;
        }
    }

    node_t *to = find_child(to_parent, to_name);
    if (to != NULL) {
        if (to == from) {
            return FS_ERR_EXISTS;  /* файл нельзя скопировать сам на себя */
        }
        if (to->type != NODE_FILE) {
            return FS_ERR_IS_DIR;
        }
        to->size = 0;              /* перезаписываем содержимое */
    } else {
        to = node_alloc(NODE_FILE, to_name);
        if (to == NULL) {
            return FS_ERR_NO_MEMORY;
        }
        link_child(to_parent, to);
    }
    return file_append(to, (const char *)from->data, from->size);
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
    case FS_OK:            return "The operation completed successfully.";
    case FS_ERR_NOT_FOUND: return "The system cannot find the file specified.";
    case FS_ERR_EXISTS:    return "A subdirectory or file already exists.";
    case FS_ERR_NOT_DIR:   return "The directory name is invalid.";
    case FS_ERR_IS_DIR:    return "Access is denied.";
    case FS_ERR_NOT_EMPTY: return "The directory is not empty.";
    case FS_ERR_BAD_NAME:  return "The filename, directory name, or volume label syntax is incorrect.";
    case FS_ERR_NO_MEMORY: return "Not enough storage is available to process this command.";
    case FS_ERR_TOO_LONG:  return "The filename or extension is too long.";
    default:               return "The system cannot complete the request.";
    }
}
