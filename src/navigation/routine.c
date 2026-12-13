#include "routine.h"

#include <stdlib.h>

void routine_free(Routine *routine)
{
    if (routine == NULL)
    {
        return;
    }
    free(routine->name);
    free(routine->declaration);
    free(routine->declaration_colors);
    free(routine);
}
