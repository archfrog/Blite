#ifndef BLITE_BUILTIN_SYNTAXES_H
#define BLITE_BUILTIN_SYNTAXES_H

/*
 * Built-in language definitions in nanorc format (C#, PHP, C/C++, Go, Python,
 * shell, Makefile, Markdown, JSON, XML/HTML, batch files, PowerShell). Later
 * rules paint over earlier ones. A rule may contain a group named "paint";
 * then only that group is colored, which lets comment rules skip "//" or "#"
 * inside strings. \G in a start/end pattern means "where the search starts".
 * "routine" lines (a BRIEF Lite extension) find declarations for Go to
 * routine (Ctrl+G), with the name in group "name".
 *
 * The source is builtin_syntaxes.nanorc; tools/gen_builtin.py turns it into
 * builtin_syntaxes.c.
 */
extern const char *const builtin_syntax_lines[];
extern const int builtin_syntax_line_count;

#endif
