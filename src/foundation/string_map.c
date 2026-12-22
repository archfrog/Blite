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
    StringMap *self = mem_zalloc(sizeof(StringMap));
    self->capacity = 16;
    self->entries = mem_zalloc(sizeof(Entry) * (size_t)self->capacity);
    return self;
}

void strmap_free(StringMap *self)
{
    if (self == NULL)
    {
        return;
    }
    for (int i = 0; i < self->capacity; i++)
    {
        free(self->entries[i].key);
    }
    free(self->entries);
    free(self);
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

static void grow(StringMap *self)
{
    int capacity = self->capacity * 2;
    Entry *entries = mem_zalloc(sizeof(Entry) * (size_t)capacity);
    for (int i = 0; i < self->capacity; i++)
    {
        if (self->entries[i].key != NULL)
        {
            *find_slot(entries, capacity, self->entries[i].key) = self->entries[i];
        }
    }
    free(self->entries);
    self->entries = entries;
    self->capacity = capacity;
}

void strmap_set(StringMap *self, const char *key, void *value)
{
    if ((self->count + 1) * 2 > self->capacity)
    {
        grow(self);
    }
    Entry *entry = find_slot(self->entries, self->capacity, key);
    if (entry->key == NULL)
    {
        entry->key = mem_strdup(key);
        self->count++;
    }
    entry->value = value;
}

void *strmap_get(const StringMap *self, const char *key)
{
    Entry *entry = find_slot(self->entries, self->capacity, key);
    if (entry->key == NULL)
    {
        return NULL;
    }
    return entry->value;
}

bool strmap_contains(const StringMap *self, const char *key)
{
    return find_slot(self->entries, self->capacity, key)->key != NULL;
}

int strmap_count(const StringMap *self)
{
    return self->count;
}

void strmap_keys(const StringMap *self, StringList *keys)
{
    for (int i = 0; i < self->capacity; i++)
    {
        if (self->entries[i].key != NULL)
        {
            strlist_add(keys, self->entries[i].key);
        }
    }
}
