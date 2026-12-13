#include "routine_list_coloring.h"

#include <stdlib.h>
#include <string.h>

#include "foundation/memory.h"
#include "rendering/color_attributes.h"
#include "routine.h"

void routine_list_coloring_init(RoutineListColoring *coloring, const PointerList *routines, int prefix_length)
{
    coloring->routines = routines;
    coloring->prefix_length = prefix_length;
    coloring->buffer = NULL;
    coloring->buffer_size = 0;
}

void routine_list_coloring_free(RoutineListColoring *coloring)
{
    free(coloring->buffer);
    coloring->buffer = NULL;
}

static void colors_of(void *context, int index, const unsigned char **colors, int *count)
{
    RoutineListColoring *coloring = context;
    if (index < 0 || index >= coloring->routines->length)
    {
        *colors = NULL;
        *count = 0;
        return;
    }
    const Routine *routine = coloring->routines->data[index];
    int size = coloring->prefix_length + routine->color_count;
    if (size > coloring->buffer_size)
    {
        coloring->buffer = mem_realloc(coloring->buffer, (size_t)size);
        coloring->buffer_size = size;
    }
    memset(coloring->buffer, COLOR_TITLE, (size_t)coloring->prefix_length);
    if (routine->color_count > 0)
    {
        memcpy(coloring->buffer + coloring->prefix_length, routine->declaration_colors, (size_t)routine->color_count);
    }
    *colors = coloring->buffer;
    *count = size;
}

PopupColoring routine_list_coloring_as_popup_coloring(RoutineListColoring *coloring)
{
    PopupColoring popup;
    popup.context = coloring;
    popup.background_attribute = COLOR_TEXT;
    popup.frame_attribute = COLOR_CURRENT_TITLE;
    popup.colors_of = colors_of;
    return popup;
}
