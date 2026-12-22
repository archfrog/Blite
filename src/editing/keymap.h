#ifndef BLITE_KEYMAP_H
#define BLITE_KEYMAP_H

#include <stdbool.h>

#include "foundation/string_list.h"

/* A command: a function and the object it works on (a C delegate). */
typedef void (*CommandFunction)(void *context);

typedef struct Command
{
    CommandFunction function;
    void *context;
} Command;

/* Maps key names ("A-x", "C-Left", "F5") to commands. */
typedef struct Keymap Keymap;

Keymap *keymap_new(void);
void keymap_free(Keymap *self);
void keymap_bind(Keymap *self, const char *key_name, CommandFunction function, void *context);
/* Finds the command for a key; returns false if the key is not bound. */
bool keymap_find(const Keymap *self, const char *key_name, Command *command);
/* Adds the names of the bound keys to `names`, sorted. */
void keymap_names(const Keymap *self, StringList *names);
bool command_equals(Command a, Command b);

#endif
