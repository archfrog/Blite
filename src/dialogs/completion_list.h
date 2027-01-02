#ifndef BLITE_COMPLETION_LIST_H
#define BLITE_COMPLETION_LIST_H

#include <stdbool.h>
#include <stddef.h>

#include "foundation/string_list.h"

/* The names that a partly typed answer can be completed with. */
typedef struct CompletionList
{
    size_t start;     /* Where in the answer the name begins, in bytes: a name replaces the text from here on. */
    bool ignores_case; /* Names match what is typed in any case. */
    bool is_pattern;   /* What is typed is a wildcard pattern that the names match, not the start they share. */
    StringList names; /* A name ends with a space if more can follow it. */
    StringList notes; /* what each name means, "" for nothing to say */
} CompletionList;

/* Where completions come from: files, or the F10 commands (an interface). */
typedef struct Completer
{
    void *context;
    /* Adds the names that match `answer` to an empty list, and sets its start. */
    void (*complete)(void *context, const char *answer, CompletionList *list);
    /*
     * Choosing a name from the list that is complete (not a folder, and nothing more can follow it) answers the question at once,
     * as Enter would; otherwise the name only goes into the answer. For questions where that can do no harm (opening a file).
     */
    bool chooses_answer;
    /* The names are files and folders: the list can go up to the folder above (".." at the top, and Backspace). */
    bool lists_folders;
    /* With lists_folders: the folder a name without one is in (the current buffer's), or NULL for the current folder. */
    const char *folder;
} Completer;

void completion_list_init(CompletionList *self);
void completion_list_free(CompletionList *self);
/* Replaces the contents with the completions of `answer`. */
void completion_list_fill(CompletionList *self, const Completer *completer, const char *answer);
/* True if `name` begins with `prefix`, with or without regard to case (ASCII only). */
bool completion_list_matches(const char *name, const char *prefix, bool ignores_case);
/* Adds the name if it matches `typed`, the part of the answer from `start`. */
void completion_list_add(CompletionList *self, const char *typed, const char *name, const char *note);
/* Adds a name that matches the pattern typed (with is_pattern set). */
void completion_list_add_match(CompletionList *self, const char *name);
/*
 * The answer with its name completed as far as all names agree (malloc'd); the answer itself if there are none. For a pattern,
 * the one name it matches, or else the answer itself: the names need not begin alike.
 */
char *completion_list_common_answer(const CompletionList *self, const char *answer);
/* The answer completed with one of the names; malloc'd. */
char *completion_list_answer_with(const CompletionList *self, const char *answer, int index);

#endif
