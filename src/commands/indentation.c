#include "indentation.h"

void indentation_free(Indentation *self)
{
    runelist_free(&self->whitespace);
}
