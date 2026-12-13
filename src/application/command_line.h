#ifndef BLITE_COMMAND_LINE_H
#define BLITE_COMMAND_LINE_H

#include "editor_settings.h"
#include "foundation/string_list.h"

typedef enum StartAction
{
    START_EDIT,
    START_SHOW_HELP,
    START_SHOW_VERSION,
    START_CHECK_SYNTAX,
    START_REPORT_ERROR,
} StartAction;

/* The parsed command line (BFLAGS first, then the arguments). */
typedef struct CommandLine
{
    StartAction action;
    EditorSettings settings;
    StringList files;
    int start_line;
    char error_message[160];
} CommandLine;

extern const char *const command_line_usage;

void command_line_parse(CommandLine *command_line, const StringList *arguments);
void command_line_free(CommandLine *command_line);

#endif
