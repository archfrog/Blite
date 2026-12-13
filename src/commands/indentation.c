#include "indentation.h"

void indentation_free(Indentation *indentation)
{
    intlist_free(&indentation->whitespace);
}
