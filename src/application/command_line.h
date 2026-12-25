#ifndef BLITE_COMMAND_LINE_H
#define BLITE_COMMAND_LINE_H

#include <stdbool.h>

#include "configuration/config_file.h"
#include "editor_settings.h"
#include "foundation/int_list.h"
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

/* What -r (--readonly) and -w (--no-readonly) ask for the files named after them. */
typedef enum AccessRequest
{
    ACCESS_UNSPECIFIED, /* neither came before the file: it opens read-only only if it can't be written */
    ACCESS_READ_ONLY,   /* -r: it opens read-only */
    ACCESS_WRITABLE,    /* -w: as unspecified, but Blite says so if the file can't be written */
} AccessRequest;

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
    AccessRequest access;    /* what the last -r or -w asked for the files named from here */
    IntList file_access;     /* the AccessRequest of each of `files`: see command_line_file_access */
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
/*
 * What was asked for the file at `index` in `files`: read-only if it was named after -r (in BLITE_FLAGS or the arguments),
 * writable if after -w, and nothing if after neither. A wildcard's files all have the request of its place.
 */
AccessRequest command_line_file_access(const CommandLine *self, int index);

#endif
