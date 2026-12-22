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
    Keymap *self = mem_zalloc(sizeof(Keymap));
    self->bindings = strmap_new();
    ptrlist_init(&self->commands);
    return self;
}

void keymap_free(Keymap *self)
{
    if (self == NULL)
    {
        return;
    }
    strmap_free(self->bindings);
    ptrlist_clear_with(&self->commands, free);
    ptrlist_free(&self->commands);
    free(self);
}

void keymap_bind(Keymap *self, const char *key_name, CommandFunction function, void *context)
{
    Command *command = mem_alloc(sizeof(Command));
    command->function = function;
    command->context = context;
    ptrlist_add(&self->commands, command);
    strmap_set(self->bindings, key_name, command);
}

bool keymap_find(const Keymap *self, const char *key_name, Command *command)
{
    Command *found = strmap_get(self->bindings, key_name);
    if (found == NULL)
    {
        command->function = NULL;
        command->context = NULL;
        return false;
    }
    *command = *found;
    return true;
}

bool command_equals(Command a, Command b)
{
    return a.function == b.function && a.context == b.context;
}

void keymap_names(const Keymap *self, StringList *names)
{
    strmap_keys(self->bindings, names);
    strlist_sort(names, strlist_compare_ordinal);
}
