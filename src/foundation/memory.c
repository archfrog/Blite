#include "memory.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void out_of_memory(void)
{
    /* The only way left to say why; whether it works or not, abort tells the system that Blite failed. */
    (void)fputs("blite: out of memory\n", stderr);
    abort();
}

void *mem_alloc(size_t size)
{
    void *block = malloc(size == 0 ? 1 : size);
    if (block == NULL)
        out_of_memory();
    return block;
}

void *mem_zalloc(size_t size)
{
    void *block = calloc(1, size == 0 ? 1 : size);
    if (block == NULL)
        out_of_memory();
    return block;
}

void *mem_realloc(void *block, size_t size)
{
    void *grown = realloc(block, size == 0 ? 1 : size);
    if (grown == NULL)
        out_of_memory();
    return grown;
}

char *mem_strdup(const char *text)
{
    return mem_strndup(text, strlen(text));
}

char *mem_strndup(const char *text, size_t length)
{
    char *copy = mem_alloc(length + 1);
    memcpy(copy, text, length);
    copy[length] = '\0';
    return copy;
}

int *mem_intdup(const int *values, int count)
{
    int *copy = mem_alloc(sizeof(int) * (size_t)(count > 0 ? count : 1));
    if (count > 0)
        memcpy(copy, values, sizeof(int) * (size_t)count);
    return copy;
}

rune *mem_runedup(const rune *values, int count)
{
    rune *copy = mem_alloc(sizeof(rune) * (size_t)(count > 0 ? count : 1));
    if (count > 0)
        memcpy(copy, values, sizeof(rune) * (size_t)count);
    return copy;
}

int mem_grow(int capacity, int needed)
{
    if (capacity < 8)
        capacity = 8;
    while (capacity < needed)
        capacity *= 2;
    return capacity;
}
