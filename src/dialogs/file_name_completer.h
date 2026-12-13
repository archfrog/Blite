#ifndef BLITE_FILE_NAME_COMPLETER_H
#define BLITE_FILE_NAME_COMPLETER_H

/*
 * Completes a partly typed file name (Tab at the Alt+E prompt) as far as all
 * candidates agree. Folders get a trailing separator; programs and object
 * files are left out.
 */
typedef struct CompletionResult
{
    char *text; /* the completed answer */
    char *note; /* the candidates or "No matches." ("" if unique) */
} CompletionResult;

CompletionResult file_name_complete(const char *typed);
void completion_result_free(CompletionResult *result);

#endif
