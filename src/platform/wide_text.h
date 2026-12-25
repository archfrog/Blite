#ifndef BLITE_WIDE_TEXT_H
#define BLITE_WIDE_TEXT_H

#ifdef _WIN32

#include <wchar.h>

/*
 * UTF-8 to UTF-16 and back, for the Windows API, which takes and gives UTF-16. A conversion that fails is reported
 * (platform/system_errors.h) and gives an empty string, which the call it is for then rejects. The results are malloc'd.
 */
wchar_t *wide_text_from_utf8(const char *text);
char *wide_text_to_utf8(const wchar_t *text);

#endif

#endif
