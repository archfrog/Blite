#ifndef BLITE_WINDOWS_CONSOLE_H
#define BLITE_WINDOWS_CONSOLE_H

#include "terminals/terminal.h"

/*
 * The Windows console (conhost or Windows Terminal) with VT output, UTF-8,
 * a thick DOS-style cursor and key records read with ReadConsoleInputW.
 * Several characters arriving at once are taken as a paste.
 */
Terminal *windows_console_open(const char **error);

#endif
