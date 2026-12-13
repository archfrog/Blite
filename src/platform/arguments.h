#ifndef BLITE_ARGUMENTS_H
#define BLITE_ARGUMENTS_H

#include "foundation/string_list.h"

/* The program's arguments (without the program name) as UTF-8, also on Windows. */
void platform_arguments(int argc, char **argv, StringList *arguments);

#endif
