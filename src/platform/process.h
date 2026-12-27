#ifndef BLITE_PROCESS_H
#define BLITE_PROCESS_H

#include <stdbool.h>
#include <stddef.h>

/*
 * Runs an interactive shell in `folder` and waits for it to end. Without a folder (NULL), or if the shell cannot start there, it
 * starts in Blite's current folder, which does not change. Returns 0, or -1 with a message in `error`.
 */
int process_run_shell(const char *shell, const char *folder, char *error, size_t error_size);
#ifdef _WIN32
/*
 * The path of the shell that Blite was started from, also if other programs are in between (malloc'd): COMSPEC is CMD.EXE in
 * PowerShell too. Without one, such as when Blite was started from the Start menu, it is COMSPEC.
 */
char *process_user_shell(void);
#endif
/* The id of the running process (for file names that must not collide with another Blite's). */
unsigned long process_id(void);
/*
 * True if a process with this id is running (on Linux also one that Blite may not signal). An id can be used again by another
 * program after its process ended, so this can be true for a process that is not a Blite.
 */
bool process_is_running(unsigned long id);

#endif
