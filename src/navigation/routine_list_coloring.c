#include "routine_list_coloring.h"

#include <stdlib.h>
#include <string.h>

#include "foundation/memory.h"
#include "rendering/color_attributes.h"
#include "routine.h"

void routine_list_coloring_init(RoutineListColoring *self, const PointerList *routines, int prefix_length)
{
    self->routines = routines;
    self->prefix_length = prefix_length;
    self->buffer = NULL;
    self->buffer_size = 0;
}

void routine_list_coloring_free(RoutineListColoring *self)
{
    free(self->buffer);
    self->buffer = NULL;
}

static void colors_of(void *context, int index, const unsigned char **colors, int *count)
{
    RoutineListColoring *self = context;
    if (index < 0 || index >= self->routines->length)
    {
        *colors = NULL;
        *count = 0;
        return;
    }
    const Routine *routine = self->routines->data[index];
    int size = self->prefix_length + routine->color_count;
    if (size > self->buffer_size)
    {
        self->buffer = mem_realloc(self->buffer, (size_t)size);
        self->buffer_size = size;
    }
    memset(self->buffer, COLOR_TITLE, (size_t)self->prefix_length);
    if (routine->color_count > 0)
    {
        memcpy(self->buffer + self->prefix_length, routine->declaration_colors, (size_t)routine->color_count);
    }
    *colors = self->buffer;
    *count = size;
}

PopupColoring routine_list_coloring_as_popup_coloring(RoutineListColoring *self)
{
    PopupColoring popup;
    popup.context = self;
    popup.background_attribute = COLOR_TEXT;
    popup.frame_attribute = COLOR_CURRENT_TITLE;
    popup.colors_of = colors_of;
    return popup;
}
