#ifndef BLITE_SYNTAX_TITLE_H
#define BLITE_SYNTAX_TITLE_H

/*
 * The name of a syntax as people write it ("C#" for "csharp", "Markdown" for "markdown"), malloc'd. A syntax Blite does not know
 * gets its own name with a capital first letter.
 */
char *syntax_title(const char *syntax_name);

#endif
