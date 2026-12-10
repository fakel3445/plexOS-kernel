#include <stddef.h>
#include <stdint.h>
#include "heap.h"

#define HEAP_SIZE (1024 * 1024)  /* 1 МиБ памяти под кучу ядра */
#define ALIGN 8                  /* все выделения выравниваются по 8 байтам */

/*
 * Заголовок каждого блока. Блоки лежат в памяти подряд, один за другим,
 * и список идёт в порядке возрастания адресов.
 */
typedef struct block {
    size_t size;         /* размер полезной части блока (без заголовка) */
    struct block *next;  /* следующий блок */
    int free;            /* 1 — свободен, 0 — занят */
} block_t;

static uint8_t heap_area[HEAP_SIZE] __attribute__((aligned(16)));
static block_t *heap_head;

/* Округление вверх до кратного ALIGN */
static size_t align_up(size_t n) {
    return (n + ALIGN - 1) & ~(size_t)(ALIGN - 1);
}

void heap_init(void) {
    heap_head = (block_t *)heap_area;
    heap_head->size = HEAP_SIZE - sizeof(block_t);
    heap_head->next = NULL;
    heap_head->free = 1;
}

void *kmalloc(size_t size) {
    if (size == 0) {
        return NULL;
    }
    size = align_up(size);

    /* Ищем первый свободный блок, который достаточно большой (first fit) */
    for (block_t *b = heap_head; b != NULL; b = b->next) {
        if (!b->free || b->size < size) {
            continue;
        }
        /* Если блок заметно больше нужного, отрезаем хвост и делаем из него новый блок */
        if (b->size >= size + sizeof(block_t) + ALIGN) {
            block_t *rest = (block_t *)((uint8_t *)(b + 1) + size);
            rest->size = b->size - size - sizeof(block_t);
            rest->next = b->next;
            rest->free = 1;
            b->size = size;
            b->next = rest;
        }
        b->free = 0;
        return b + 1;  /* полезная часть начинается сразу за заголовком */
    }
    return NULL;  /* свободного места нет */
}

void kfree(void *ptr) {
    if (ptr == NULL) {
        return;
    }
    block_t *b = (block_t *)ptr - 1;
    b->free = 1;

    /* Склеиваем соседние свободные блоки, чтобы память не дробилась на мелкие куски */
    block_t *cur = heap_head;
    while (cur != NULL && cur->next != NULL) {
        if (cur->free && cur->next->free) {
            cur->size += sizeof(block_t) + cur->next->size;
            cur->next = cur->next->next;
        } else {
            cur = cur->next;
        }
    }
}

void heap_stats(heap_stats_t *out) {
    out->total = HEAP_SIZE;
    out->used = 0;
    out->free = 0;
    out->blocks = 0;
    for (block_t *b = heap_head; b != NULL; b = b->next) {
        out->blocks++;
        if (b->free) {
            out->free += b->size;
        } else {
            out->used += b->size;
        }
    }
}
