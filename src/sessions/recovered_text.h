#ifndef BLITE_RECOVERED_TEXT_H
#define BLITE_RECOVERED_TEXT_H

#include <stddef.h>

/* The text of a recovery file that a Blite left when it was stopped (see RecoveryStore). */
typedef struct RecoveredText
{
    char *recovery_path; /* owned: the recovery file */
    char *file_path;     /* owned: the full path of the buffer's file, "" for a buffer without a file */
    long long saved;     /* when it was written, in seconds since 1970 */
    char *data;          /* owned: the text, as saving the buffer would write it (not NUL-terminated) */
    size_t length;
} RecoveredText;

/* Takes ownership of the three strings; data may be NULL when length is 0. */
RecoveredText *recovered_text_new(char *recovery_path, char *file_path, long long saved, char *data, size_t length);
void recovered_text_free(RecoveredText *self);
/* When it was written, as "2026-12-21 00:31" in local time, into `buffer`. */
void recovered_text_time(const RecoveredText *self, char *buffer, size_t size);

#endif
