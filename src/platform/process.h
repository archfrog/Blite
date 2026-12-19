#ifndef BLITE_PROCESS_H
#define BLITE_PROCESS_H

#include <stddef.h>

/*
 * Runs an interactive shell in `folder` and waits for it to end. Without a folder (NULL), or if the shell cannot start there, it
 * starts in Blite's current folder, which does not change. Returns 0, or -1 with a message in `error`.
 */
int process_run_shell(const char *shell, const char *folder, char *error, size_t error_size);
/* The id of the running process (for file names that must not collide with another Blite's). */
unsigned long process_id(void);

#endif
