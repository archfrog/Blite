#include "routine.h"

#include <stdlib.h>

void routine_free(Routine *self)
{
    if (self == NULL)
    {
        return;
    }
    free(self->name);
    free(self->declaration);
    free(self->declaration_colors);
    free(self);
}
