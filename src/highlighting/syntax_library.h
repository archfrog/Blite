#ifndef BLITE_SYNTAX_LIBRARY_H
#define BLITE_SYNTAX_LIBRARY_H

#include <stdio.h>

#include "foundation/string_list.h"
#include "syntax_definition.h"

/*
 * All known languages, read from nanorc-format definitions: the user's
 * folder first, then the built-in set, then (on Linux) the installed nano's
 * own files, then the copy of nano's files that comes with blite
 * ("nano-syntax" next to the executable). The first definition of a name wins.
 */
typedef struct SyntaxLibrary SyntaxLibrary;

SyntaxLibrary *syntax_library_load(void);
void syntax_library_free(SyntaxLibrary *library);
/* Drops the compiled rules of every language, so they are compiled again with new colors. */
void syntax_library_forget_compiled_rules(SyntaxLibrary *library);
SyntaxDefinition *syntax_library_find(const SyntaxLibrary *library, const char *name);
void syntax_library_names(const SyntaxLibrary *library, StringList *names);
/* The language for a file name or its first line; the "default" syntax (or NULL) otherwise. */
SyntaxDefinition *syntax_library_detect(const SyntaxLibrary *library, const char *file_name, const int *first_line, int length);
/* Compiles every pattern and reports the ones that cannot be used; returns 0 if all are usable. */
int syntax_library_check(const SyntaxLibrary *library, FILE *output);

#endif
