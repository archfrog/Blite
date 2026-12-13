#ifndef BLITE_EDIT_OPERATION_H
#define BLITE_EDIT_OPERATION_H

#include "text_position.h"

/* One insertion or deletion, as recorded for undo. Owns its text. */
typedef struct EditOperation
{
    int is_insertion;
    TextPosition position;
    int *text;
    int length;
} EditOperation;

EditOperation *edit_operation_new(int is_insertion, TextPosition position, const int *text, int length);
void edit_operation_free(EditOperation *operation);
TextPosition edit_operation_end(const EditOperation *operation);

#endif
