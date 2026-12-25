#ifndef BLITE_SYNTAX_LIBRARY_H
#define BLITE_SYNTAX_LIBRARY_H

#include <stdio.h>

#include "foundation/rune.h"
#include "foundation/string_list.h"
#include "syntax_definition.h"

/*
 * All known languages, read from nanorc-format definitions: the user's folder first, then a folder given with --syntax-folder,
 * then the syntaxes embedded in Blite (see builtin_syntaxes.h). The first definition of a name wins, and the first one that fits
 * a file.
 */
typedef struct SyntaxLibrary SyntaxLibrary;

/*
 * `folder` is a tree of .nanorc files, such as a newer nano's, or NULL. As in nano, the last of its syntaxes that fits a file is
 * used. Folders below it are read too, except hidden ones.
 */
SyntaxLibrary *syntax_library_load(const char *folder);
/* How many files were read from the folder given to syntax_library_load. */
int syntax_library_folder_file_count(const SyntaxLibrary *self);
void syntax_library_free(SyntaxLibrary *self);
/* Drops the compiled rules of every language, so they are compiled again with new colors. */
void syntax_library_forget_compiled_rules(SyntaxLibrary *self);
SyntaxDefinition *syntax_library_find(const SyntaxLibrary *self, const char *name);
void syntax_library_names(const SyntaxLibrary *self, StringList *names);
/* The language for a file name or its first line; the "default" syntax (or NULL) otherwise. */
SyntaxDefinition *syntax_library_detect(const SyntaxLibrary *self, const char *file_name, const rune *first_line, int length);
/*
 * Compiles every pattern and reports the ones that cannot be used, what was read from the folder given to syntax_library_load,
 * and the totals, on `output`; returns 0 if all patterns are usable. A failed write stays in `output`'s error flag, for the caller
 * to check (main does, at the end).
 */
int syntax_library_check(const SyntaxLibrary *self, FILE *output);

#endif
