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
 * The line ending of a file's contents: CRLF if at least half of its LFs follow a CR, otherwise LF if it has any. CR only if
 * there are CRs and no LF at all, so a stray CR in another file stays a character. The default if there is neither.
 */
LineEnding line_ending_detect(const char *data, size_t length);
/* The characters written at the end of a line. */
const char *line_ending_text(LineEnding line_ending);
/* "LF", "CRLF" or "CR". */
const char *line_ending_name(LineEnding line_ending);
/* Finds a line ending by its name, ignoring case; returns false and leaves *line_ending unchanged if there is none. */
bool line_ending_parse(const char *name, LineEnding *line_ending);

#endif
