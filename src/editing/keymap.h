#ifndef BLITE_KEYMAP_H
#define BLITE_KEYMAP_H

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
void keymap_free(Keymap *keymap);
void keymap_bind(Keymap *keymap, const char *key_name, CommandFunction function, void *context);
/* Finds the command for a key; returns 0 if the key is not bound. */
int keymap_find(const Keymap *keymap, const char *key_name, Command *command);
int command_equals(Command a, Command b);

#endif
