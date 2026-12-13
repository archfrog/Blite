#include "keymap.h"

#include <stdlib.h>

#include "foundation/memory.h"
#include "foundation/pointer_list.h"
#include "foundation/string_map.h"

struct Keymap
{
    StringMap *bindings;  /* key name -> Command* */
    PointerList commands; /* owned Command* */
};

Keymap *keymap_new(void)
{
    Keymap *keymap = mem_zalloc(sizeof(Keymap));
    keymap->bindings = strmap_new();
    ptrlist_init(&keymap->commands);
    return keymap;
}

void keymap_free(Keymap *keymap)
{
    if (keymap == NULL)
    {
        return;
    }
    strmap_free(keymap->bindings);
    ptrlist_clear_with(&keymap->commands, free);
    ptrlist_free(&keymap->commands);
    free(keymap);
}

void keymap_bind(Keymap *keymap, const char *key_name, CommandFunction function, void *context)
{
    Command *command = mem_alloc(sizeof(Command));
    command->function = function;
    command->context = context;
    ptrlist_add(&keymap->commands, command);
    strmap_set(keymap->bindings, key_name, command);
}

int keymap_find(const Keymap *keymap, const char *key_name, Command *command)
{
    Command *found = strmap_get(keymap->bindings, key_name);
    if (found == NULL)
    {
        command->function = NULL;
        command->context = NULL;
        return 0;
    }
    *command = *found;
    return 1;
}

int command_equals(Command a, Command b)
{
    return a.function == b.function && a.context == b.context;
}
