#ifndef BLITE_UNIX_TERMINAL_H
#define BLITE_UNIX_TERMINAL_H

#include "terminals/terminal.h"

/*
 * The terminal on Linux (and other Unix systems): raw mode with termios,
 * the alternate screen, bracketed paste, xterm modifyOtherKeys, the kitty
 * keyboard protocol's first level and keypad application mode. Window size changes (SIGWINCH) become redraw events.
 */
Terminal *unix_terminal_open(const char **error);

#endif
