#ifndef BLITE_SEARCH_SETTINGS_H
#define BLITE_SEARCH_SETTINGS_H

#include <stdbool.h>

/* The search options (Ctrl+F5, Ctrl+F6) and the last search and translate patterns. */
typedef struct SearchSettings
{
    bool regular_expressions;
    bool case_sensitive;
    char *search_pattern;
    bool search_backward;
    char *translate_pattern;
    char *replacement;
    bool translate_backward;
} SearchSettings;

void search_settings_init(SearchSettings *self);
void search_settings_free(SearchSettings *self);
/* Replaces a string field with a copy of `value`. */
void search_settings_set(char **field, const char *value);

#endif
