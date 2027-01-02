#ifndef BLITE_COMMAND_OUTPUT_H
#define BLITE_COMMAND_OUTPUT_H

#include <stdbool.h>

#include "foundation/string_builder.h"

/* At most this much of a command's output is kept; the rest is still shown, and the command is not stopped. */
#define COMMAND_OUTPUT_MAX_BYTES (64 * 1024 * 1024)

/* How a command ended. */
typedef enum CommandEnd
{
    COMMAND_NOT_STARTED, /* see `error` */
    COMMAND_EXITED,      /* see `exit_status` */
    COMMAND_STOPPED      /* by Ctrl+C or another signal */
} CommandEnd;

/* What a command wrote, and how it ended. */
typedef struct CommandOutput
{
    StringBuilder text;   /* standard output and standard error together, as written: UTF-8 or Latin-1, own line endings */
    bool is_cut;          /* more than COMMAND_OUTPUT_MAX_BYTES came, and only those are in `text` */
    CommandEnd end;
    int exit_status;      /* for COMMAND_EXITED */
    char error[256];      /* for COMMAND_NOT_STARTED */
} CommandOutput;

void command_output_init(CommandOutput *self);
void command_output_free(CommandOutput *self);

/*
 * Runs `command` in the current folder, and waits for it to end: with the user's shell ($SHELL -i +m -c, which reads ~/.bashrc and
 * the like; fish and csh with -c), /bin/sh -c without a $SHELL, or cmd.exe /c on Windows.
 * The terminal must be given up first (terminal_suspend, SUSPEND_ON_EDITOR_SCREEN): the command reads from it, and what it
 * writes is shown there as it comes and kept in `text`. Ctrl+C stops the command, not Blite. On Windows, output that is not UTF-8
 * is converted from the console's code page to UTF-8.
 */
void command_output_run(CommandOutput *self, const char *command);

#endif
