#ifndef BLITE_FILE_NAME_COMPLETER_H
#define BLITE_FILE_NAME_COMPLETER_H

#include "completion_list.h"

/*
 * Completes a partly typed file name, for a Completer; the context is not used. Folders get a trailing separator; programs and
 * object files are left out, and hidden files unless the name starts with a dot.
 */
void file_name_complete(void *context, const char *answer, CompletionList *list);
/* The same, but only folders. */
void folder_name_complete(void *context, const char *answer, CompletionList *list);

#endif
