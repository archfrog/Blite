#ifndef BLITE_ERROR_REASON_H
#define BLITE_ERROR_REASON_H

/*
 * Why a system call failed, in words the user reads, the same on Linux and Windows (Mikael's choice): a failure that the two
 * systems share reads alike, "Permission denied" for EACCES and for ERROR_ACCESS_DENIED, in US English, and with the same words
 * in every build (glibc and musl word some errors differently). The texts are glibc's where it has one. A failure not in Blite's
 * list gets the system's own text: strerror's (C locale, as Blite never calls setlocale), or on Windows FormatMessageA's in US
 * English with the number, "... (error 1234)", or the number alone, "error 1234", when no US English text is installed.
 */
#define ERROR_REASON_SIZE 192

/* A reason as a value: no memory is needed for it, so it can be given when memory has run out too. */
typedef struct ErrorReason
{
    char text[ERROR_REASON_SIZE]; /* no period at the end: "Permission denied" */
} ErrorReason;

/* The reason for an errno `code`. */
ErrorReason error_reason_of_errno(int code);
/*
 * The reason for a Windows error `code` (GetLastError()). Blite's own list needs no Windows headers, so it is there on every
 * system; the system's own text only on Windows (elsewhere "error 1234").
 */
ErrorReason error_reason_of_windows(unsigned long code);
#ifdef _WIN32
/* The reason for GetLastError(), which must be read before anything else is called. */
ErrorReason error_reason_of_last_windows_error(void);
#endif

#endif
