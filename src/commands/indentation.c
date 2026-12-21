#include "indentation.h"

void indentation_free(Indentation *self)
{
    intlist_free(&self->whitespace);
}
