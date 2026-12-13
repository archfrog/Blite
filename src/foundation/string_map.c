#include "string_map.h"

#include <stdlib.h>
#include <string.h>

#include "memory.h"

typedef struct Entry
{
    char *key;
    void *value;
} Entry;

struct StringMap
{
    Entry *entries;
    int capacity;
    int count;
};

static unsigned int hash(const char *key)
{
    unsigned int value = 2166136261u;
    for (const unsigned char *p = (const unsigned char *)key; *p != 0; p++)
    {
        value = (value ^ *p) * 16777619u;
    }
    return value;
}

StringMap *strmap_new(void)
{
    StringMap *map = mem_zalloc(sizeof(StringMap));
    map->capacity = 16;
    map->entries = mem_zalloc(sizeof(Entry) * (size_t)map->capacity);
    return map;
}

void strmap_free(StringMap *map)
{
    if (map == NULL)
    {
        return;
    }
    for (int i = 0; i < map->capacity; i++)
    {
        free(map->entries[i].key);
    }
    free(map->entries);
    free(map);
}

static Entry *find_slot(Entry *entries, int capacity, const char *key)
{
    unsigned int index = hash(key) & (unsigned int)(capacity - 1);
    while (entries[index].key != NULL && strcmp(entries[index].key, key) != 0)
    {
        index = (index + 1) & (unsigned int)(capacity - 1);
    }
    return &entries[index];
}

static void grow(StringMap *map)
{
    int capacity = map->capacity * 2;
    Entry *entries = mem_zalloc(sizeof(Entry) * (size_t)capacity);
    for (int i = 0; i < map->capacity; i++)
    {
        if (map->entries[i].key != NULL)
        {
            *find_slot(entries, capacity, map->entries[i].key) = map->entries[i];
        }
    }
    free(map->entries);
    map->entries = entries;
    map->capacity = capacity;
}

void strmap_set(StringMap *map, const char *key, void *value)
{
    if ((map->count + 1) * 2 > map->capacity)
    {
        grow(map);
    }
    Entry *entry = find_slot(map->entries, map->capacity, key);
    if (entry->key == NULL)
    {
        entry->key = mem_strdup(key);
        map->count++;
    }
    entry->value = value;
}

void *strmap_get(const StringMap *map, const char *key)
{
    Entry *entry = find_slot(map->entries, map->capacity, key);
    if (entry->key == NULL)
    {
        return NULL;
    }
    return entry->value;
}

int strmap_contains(const StringMap *map, const char *key)
{
    return find_slot(map->entries, map->capacity, key)->key != NULL;
}

int strmap_count(const StringMap *map)
{
    return map->count;
}
