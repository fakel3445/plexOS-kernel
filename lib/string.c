#include <stddef.h>
#include <stdint.h>

/*
 * Компилятор сам вставляет вызовы memcpy и memset, например при копировании структур,
 * поэтому эти функции нужны, даже если в коде вы их явно не вызываете.
 * Сборка запрещает компилятору превращать эти циклы обратно в вызовы memcpy,
 * иначе функция вызывала бы сама себя (см. флаг -fno-tree-loop-distribute-patterns).
 */

void *memcpy(void *dest, const void *src, size_t n) {
    uint8_t *d = dest;
    const uint8_t *s = src;
    for (size_t i = 0; i < n; i++) {
        d[i] = s[i];
    }
    return dest;
}

void *memset(void *s, int c, size_t n) {
    uint8_t *p = s;
    for (size_t i = 0; i < n; i++) {
        p[i] = (uint8_t)c;
    }
    return s;
}

/* В отличие от memcpy, области памяти могут перекрываться: копируем в нужном направлении */
void *memmove(void *dest, const void *src, size_t n) {
    uint8_t *d = dest;
    const uint8_t *s = src;
    if (d < s) {
        for (size_t i = 0; i < n; i++) {
            d[i] = s[i];
        }
    } else if (d > s) {
        for (size_t i = n; i > 0; i--) {
            d[i - 1] = s[i - 1];
        }
    }
    return dest;
}

int memcmp(const void *a, const void *b, size_t n) {
    const uint8_t *p = a;
    const uint8_t *q = b;
    for (size_t i = 0; i < n; i++) {
        if (p[i] != q[i]) {
            return (int)p[i] - (int)q[i];
        }
    }
    return 0;
}
