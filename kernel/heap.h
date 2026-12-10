#ifndef HEAP_H
#define HEAP_H

#include <stddef.h>

/* Статистика кучи для команды mem */
typedef struct {
    size_t total;   /* размер всей области кучи */
    size_t used;    /* байт в занятых блоках (только полезная часть) */
    size_t free;    /* байт в свободных блоках (только полезная часть) */
    size_t blocks;  /* сколько блоков сейчас в куче */
} heap_stats_t;

/* Подготовить кучу. Вызвать один раз до первого kmalloc. */
void heap_init(void);

/* Выделить size байт. Возвращает NULL, если памяти не хватает. */
void *kmalloc(size_t size);

/* Освободить память, выделенную kmalloc. kfree(NULL) ничего не делает. */
void kfree(void *ptr);

/* Заполнить статистику использования кучи */
void heap_stats(heap_stats_t *out);

#endif
