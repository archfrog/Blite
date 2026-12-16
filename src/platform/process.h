#ifndef BLITE_PROCESS_H
#define BLITE_PROCESS_H

#include <stddef.h>

/* Runs an interactive shell and waits for it to end. Returns 0, or -1 with a message in `error`. */
int process_run_shell(const char *shell, char *error, size_t error_size);
/* The id of the running process (for file names that must not collide with another Blite's). */
unsigned long process_id(void);

#endif
