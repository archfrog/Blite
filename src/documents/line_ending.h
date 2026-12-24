#ifndef BLITE_LINE_ENDING_H
#define BLITE_LINE_ENDING_H

#include <stdbool.h>
#include <stddef.h>

/* What separates the lines of a file. */
typedef enum LineEnding
{
    LINE_ENDING_LF,   /* Unix */
    LINE_ENDING_CRLF, /* DOS and Windows */
    LINE_ENDING_CR,   /* classic Mac OS */
} LineEnding;

/* The number of kinds of line endings above. */
#define LINE_ENDING_KINDS 3

/* The line ending of new files: CRLF on Windows, LF elsewhere. */
LineEnding line_ending_default(void);
/*
 * The line ending most of a file's lines have (CR LF, LF alone or CR alone), which its new lines get when it has no other to
 * give them; a tie goes to LF, then CRLF. `fallback` if the file has no line ending at all.
 */
LineEnding line_ending_detect(const char *data, size_t length, LineEnding fallback);
/* The characters written at the end of a line. */
const char *line_ending_text(LineEnding line_ending);
/* "LF", "CRLF" or "CR". */
const char *line_ending_name(LineEnding line_ending);
/* Finds a line ending by its name, ignoring case; returns false and leaves *line_ending unchanged if there is none. */
bool line_ending_parse(const char *name, LineEnding *line_ending);

#endif
