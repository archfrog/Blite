#ifndef BLITE_MEMORY_H
#define BLITE_MEMORY_H

#include <stddef.h>

#include "rune.h"

/* Allocation that never returns NULL: running out of memory ends the program. */
void *mem_alloc(size_t size);
void *mem_zalloc(size_t size);
void *mem_realloc(void *block, size_t size);
char *mem_strdup(const char *text);
char *mem_strndup(const char *text, size_t length);
int *mem_intdup(const int *values, int count);
rune *mem_runedup(const rune *values, int count);

/* Grows a capacity (doubling, at least 8) until it can hold `needed` items. */
int mem_grow(int capacity, int needed);

#endif
