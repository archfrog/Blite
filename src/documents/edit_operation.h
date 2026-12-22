#ifndef BLITE_EDIT_OPERATION_H
#define BLITE_EDIT_OPERATION_H

#include <stdbool.h>

#include "foundation/rune.h"
#include "text_position.h"

/* One insertion or deletion, as recorded for undo. Owns its text. */
typedef struct EditOperation
{
    bool is_insertion;
    TextPosition position;
    rune *text;
    int length;
} EditOperation;

EditOperation *edit_operation_new(bool is_insertion, TextPosition position, const rune *text, int length);
void edit_operation_free(EditOperation *self);
TextPosition edit_operation_end(const EditOperation *self);

#endif
