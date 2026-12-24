#include "routine_list_coloring.h"

#include <stdlib.h>
#include <string.h>

#include "foundation/memory.h"
#include "rendering/color_attributes.h"
#include "routine.h"

void routine_list_coloring_init(RoutineListColoring *self, const PointerList *routines, const ListFilter *filter,
                                 int prefix_length)
{
    self->routines = routines;
    self->filter = filter;
    self->prefix_length = prefix_length;
    self->buffer = NULL;
    self->buffer_size = 0;
}

void routine_list_coloring_free(RoutineListColoring *self)
{
    free(self->buffer);
    self->buffer = NULL;
}

/* Gives `length` colors from `start` on the `attribute`, as far as the `size` colors go. */
static void paint(unsigned char *colors, int size, int start, int length, unsigned char attribute)
{
    for (int i = start < 0 ? 0 : start; i < start + length && i < size; i++)
    {
        colors[i] = attribute;
    }
}

static void colors_of(void *context, int index, const unsigned char **colors, int *count)
{
    RoutineListColoring *self = context;
    if (index < 0 || index >= list_filter_count(self->filter))
    {
        *colors = NULL;
        *count = 0;
        return;
    }
    const Routine *routine = self->routines->data[list_filter_item(self->filter, index)];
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
    paint(self->buffer, size, self->prefix_length + routine->name_start, routine->name_length, COLOR_ROUTINE_NAME);
    if (routine->tags_start >= 0)
    {
        paint(self->buffer, size, self->prefix_length + routine->tags_start, size, COLOR_TITLE);
    }
    list_filter_mark_match(self->filter, index, self->buffer, size, self->prefix_length + routine->name_start);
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
