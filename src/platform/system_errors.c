#include "system_errors.h"

#include <stdio.h>
#include <string.h>

#include "foundation/memory.h"
#include "foundation/string_builder.h"
#include "platform/error_reason.h"

#ifdef _WIN32
#include <windows.h>
#endif

#define MESSAGE_SIZE 512

/* The failures waiting to be shown, oldest first; process-wide (see the header). */
static char waiting[SYSTEM_ERRORS_MAX][MESSAGE_SIZE];
static int waiting_count = 0;
static int left_out_count = 0;

/* `source` from "src/" on ("platform/file_system.c"), as __FILE__ holds the path the compiler was given. */
static const char *source_name(const char *source)
{
    const char *found = strstr(source, "src/");
    if (found == NULL)
        found = strstr(source, "src\\");
    return found != NULL ? found + 4 : source;
}

void system_errors_add(const char *call, const char *source, int line, const char *reason, const char *subject)
{
    if (waiting_count == SYSTEM_ERRORS_MAX)
    {
        left_out_count++;
        return;
    }
    char *message = waiting[waiting_count++];
    if (subject != NULL && subject[0] != '\0')
        snprintf(message, MESSAGE_SIZE, "%s failed for %s (%s:%d): %s.", call, subject, source_name(source), line, reason);
    else
        snprintf(message, MESSAGE_SIZE, "%s failed (%s:%d): %s.", call, source_name(source), line, reason);
}

/* The reasons are in US English, so that bug reports can be read (error_reason.h). */
void system_errors_add_errno(const char *call, const char *source, int line, int code, const char *subject)
{
    system_errors_add(call, source, line, error_reason_of_errno(code).text, subject);
}

#ifdef _WIN32
void system_errors_add_windows(const char *call, const char *source, int line, const char *subject)
{
    system_errors_add(call, source, line, error_reason_of_last_windows_error().text, subject);
}
#endif

bool system_errors_any(void)
{
    return waiting_count > 0;
}

char *system_errors_take(void)
{
    if (waiting_count == 0)
        return NULL;
    StringBuilder message;
    sb_init(&message);
    sb_append(&message, waiting[0]);
    waiting_count--;
    memmove(waiting[0], waiting[1], (size_t)waiting_count * MESSAGE_SIZE);
    if (waiting_count == 0 && left_out_count > 0)
    {
        if (left_out_count == 1)
            sb_append(&message, " One more failed call was left out.");
        else
            sb_append_format(&message, " %d more failed calls were left out.", left_out_count);
        left_out_count = 0;
    }
    return sb_take(&message);
}
