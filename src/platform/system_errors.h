#ifndef BLITE_SYSTEM_ERRORS_H
#define BLITE_SYSTEM_ERRORS_H

#include <stdbool.h>

/*
 * Failed system calls that could not be reported where they happened, as the code there can't reach the user (closing a file
 * after reading it, flushing a folder after saving). The main loop shows each one in an error popup, with the call and its place
 * in the source, so that the user can report it (Mikael's choice: Blite never ignores a failure).
 *
 * The list is kept for the whole process, as errno is: one of the few exceptions to "no global mutable state" (Mikael's choice
 * over passing a place for errors to every platform function). It holds at most SYSTEM_ERRORS_MAX failures until they are shown;
 * later ones are counted, not kept. Adding needs no memory, so it works when memory has run out too.
 */
#define SYSTEM_ERRORS_MAX 8

/*
 * Records a failed call: `call` is the function that failed ("fclose"), `source` and `line` where (__FILE__ and __LINE__),
 * `reason` why ("Input/output error"), and `subject` what it was about (a file's name), or NULL. Use SYSTEM_ERROR or
 * SYSTEM_ERROR_WINDOWS.
 */
void system_errors_add(const char *call, const char *source, int line, const char *reason, const char *subject);
/* Records a call that failed with an errno `code`. */
#define SYSTEM_ERROR(call, code, subject) system_errors_add_errno(call, __FILE__, __LINE__, code, subject)
void system_errors_add_errno(const char *call, const char *source, int line, int code, const char *subject);
#ifdef _WIN32
/* Records a Windows API call that failed; the reason is GetLastError(), which must be read before anything else is called. */
#define SYSTEM_ERROR_WINDOWS(call, subject) system_errors_add_windows(call, __FILE__, __LINE__, subject)
void system_errors_add_windows(const char *call, const char *source, int line, const char *subject);
#endif

/* True if failures wait to be shown. */
bool system_errors_any(void);
/*
 * The oldest failure waiting, as a message for the user (malloc'd), and removes it from the list; NULL if none waits. When
 * failures had to be left out, the last message says how many.
 */
char *system_errors_take(void);

#endif
