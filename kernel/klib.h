#ifndef KLIB_H
#define KLIB_H

/*
 * Базовые функции для работы с памятью и строками.
 * Реализация находится в lib/string.c. Стандартная библиотека C ядру недоступна.
 */

#include <stddef.h>

void *memcpy(void *dest, const void *src, size_t n);
void *memset(void *s, int c, size_t n);
void *memmove(void *dest, const void *src, size_t n);
int memcmp(const void *a, const void *b, size_t n);

size_t strlen(const char *s);
int strcmp(const char *a, const char *b);

/* Сравнение строк без учёта регистра латинских букв (так работает Windows с именами файлов) */
int strcmp_nocase(const char *a, const char *b);

#endif
