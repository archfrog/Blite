#ifndef BLITE_BUILTIN_SYNTAXES_H
#define BLITE_BUILTIN_SYNTAXES_H

#include <stddef.h>

/*
 * The syntax files embedded in Blite, in the order in which they are read: Blite's own, GNU nano's ("nano-syntax" in the
 * repository) and those of a larger collection ("more-syntax"). Later rules paint over earlier ones.
 *
 * Blite's own (builtin_syntaxes.nanorc) use some extensions. A rule may contain a group named "paint"; then only that group is
 * colored, which lets comment rules skip "//" or "#" inside strings. \G in a start/end pattern means "where the search starts".
 * "routine" lines find declarations for Go to routine (Ctrl+G), with the name in group "name".
 *
 * tools/gen_builtin.py turns the files into builtin_syntaxes.c.
 */
typedef struct BuiltinSyntaxFile
{
    const char *source; /* "built-in", or the file's path in the repository */
    const char *text;   /* to be read without the NULs in it: they separate the string literals it is made of */
    size_t size;        /* with the NULs */
} BuiltinSyntaxFile;

extern const BuiltinSyntaxFile builtin_syntax_files[];
extern const int builtin_syntax_file_count;

#endif
