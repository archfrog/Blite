#ifndef BLITE_KEYMAP_H
#define BLITE_KEYMAP_H

#include <stdbool.h>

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
bool command_equals(Command a, Command b);

#endif
