#ifndef BLITE_STRING_MAP_H
#define BLITE_STRING_MAP_H

/* A hash map from strings (copied) to pointers (not owned). */
typedef struct StringMap StringMap;

StringMap *strmap_new(void);
void strmap_free(StringMap *map);
void strmap_set(StringMap *map, const char *key, void *value);
/* The value for `key`, or NULL. */
void *strmap_get(const StringMap *map, const char *key);
int strmap_contains(const StringMap *map, const char *key);
int strmap_count(const StringMap *map);

#endif
