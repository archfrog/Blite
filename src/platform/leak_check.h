#ifndef BLITE_LEAK_CHECK_H
#define BLITE_LEAK_CHECK_H

#include <stdbool.h>

/*
 * Memory leaks in a Blite that the tests end. The harness ends Blite with a signal, so LeakSanitizer, which reports at a normal
 * exit, would never see the leaks of the editor at work. In a build with AddressSanitizer, SIGUSR1 asks for the check instead
 * (unix_terminal.c), and only there: every other build has neither the check nor the signal, so SIGUSR1 ends it as by default.
 */

/* True in a build with AddressSanitizer (and so LeakSanitizer), where leak_check_and_exit checks. */
bool leak_check_available(void);
/*
 * Reports the memory that nothing points to anymore (to LeakSanitizer's log) and ends the process at once, as a killed one would
 * end: no recovery files, no session, the terminal left as it is. Exits with 1 if there were leaks, else 0. Does nothing in a
 * build without AddressSanitizer.
 */
void leak_check_and_exit(void);

#endif
