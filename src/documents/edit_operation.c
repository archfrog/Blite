#include "edit_operation.h"

#include <stdlib.h>

#include "foundation/memory.h"

EditOperation *edit_operation_new(int is_insertion, TextPosition position, const int *text, int length)
{
    EditOperation *operation = mem_alloc(sizeof(EditOperation));
    operation->is_insertion = is_insertion;
    operation->position = position;
    operation->text = mem_intdup(text, length);
    operation->length = length;
    return operation;
}

void edit_operation_free(EditOperation *operation)
{
    if (operation == NULL)
    {
        return;
    }
    free(operation->text);
    free(operation);
}

TextPosition edit_operation_end(const EditOperation *operation)
{
    return text_position_after_insertion(operation->position, operation->text, operation->length);
}
