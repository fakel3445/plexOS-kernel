#include <stddef.h>
#include <stdint.h>
#include "klib.h"

/*
 * Простые реализации функций для работы с памятью и строками.
 * Компилятор сам вставляет вызовы memcpy и memset, например при копировании структур,
 * поэтому эти функции нужны, даже если в коде вы их явно не вызываете.
 * Флаг -fno-tree-loop-distribute-patterns в Makefile не даёт компилятору превратить
 * циклы ниже обратно в вызов memcpy (иначе функция вызывала бы сама себя).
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

/* Длина строки без завершающего нулевого байта */
size_t strlen(const char *s) {
    size_t n = 0;
    while (s[n] != '\0') {
        n++;
    }
    return n;
}

/* Сравнение строк: 0 — равны, меньше нуля — a меньше b, больше нуля — a больше b */
int strcmp(const char *a, const char *b) {
    while (*a != '\0' && *a == *b) {
        a++;
        b++;
    }
    return (int)(unsigned char)*a - (int)(unsigned char)*b;
}

/* Перевести латинскую заглавную букву в строчную; остальные символы не меняются */
static int lower_ascii(int c) {
    return (c >= 'A' && c <= 'Z') ? c + ('a' - 'A') : c;
}

/* Сравнение строк без учёта регистра латинских букв */
int strcmp_nocase(const char *a, const char *b) {
    while (*a != '\0' && lower_ascii((unsigned char)*a) == lower_ascii((unsigned char)*b)) {
        a++;
        b++;
    }
    return lower_ascii((unsigned char)*a) - lower_ascii((unsigned char)*b);
}
