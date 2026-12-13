#ifndef BLITE_SEARCH_SETTINGS_H
#define BLITE_SEARCH_SETTINGS_H

/* The search options (Ctrl+F5, Ctrl+F6) and the last search and translate patterns. */
typedef struct SearchSettings
{
    int regular_expressions;
    int case_sensitive;
    char *search_pattern;
    int search_backward;
    char *translate_pattern;
    char *replacement;
    int translate_backward;
} SearchSettings;

void search_settings_init(SearchSettings *settings);
void search_settings_free(SearchSettings *settings);
/* Replaces a string field with a copy of `value`. */
void search_settings_set(char **field, const char *value);

#endif
