#ifndef BLITE_COMMAND_LINE_H
#define BLITE_COMMAND_LINE_H

#include <stdbool.h>

#include "configuration/config_file.h"
#include "editor_settings.h"
#include "foundation/string_list.h"

/* The environment variable that holds options given before the command line's. */
#define COMMAND_LINE_FLAGS_VARIABLE "BLITE_FLAGS"

typedef enum StartAction
{
    START_EDIT,
    START_SHOW_HELP,
    START_SHOW_VERSION,
    START_CHECK_SYNTAX,
    START_CHECK_MANUAL,
    START_REPORT_ERROR,
    START_FAILED,            /* Something failed and has been reported. */
} StartAction;

/*
 * The parsed command line: BLITE_FLAGS, then the global file's [settings], then the project file's [settings], then the
 * arguments.
 */
typedef struct CommandLine
{
    StartAction action;
    EditorSettings settings;
    StringList files;
    int start_line;
    bool read_only;          /* --readonly: the files of the command line open read-only */
    bool new_session;        /* --new-session: make the current folder a project */
    char error_message[160];
    StringList messages;     /* problems found in the configuration files, to show when the editor starts */
    StringList startup;      /* the global file's [startup] files: as written ("~/notes/TODO.md"), maybe wildcards */
} CommandLine;

extern const char *const command_line_usage;

/*
 * Parses the options in BLITE_FLAGS, then applies the [settings] of the global file `global` and then of `project`, then
 * parses `arguments`; each one overrides the ones before it. `global` and `project` are NULL when there is no such file.
 */
void command_line_parse(CommandLine *self, const StringList *arguments, const ConfigFile *global,
                        const ConfigFile *project);
void command_line_free(CommandLine *self);

#endif
