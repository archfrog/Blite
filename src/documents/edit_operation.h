#ifndef BLITE_EDIT_OPERATION_H
#define BLITE_EDIT_OPERATION_H

#include <stdbool.h>

#include "foundation/rune.h"
#include "line_ending.h"
#include "text_position.h"

/* What an EditOperation changed. */
typedef enum EditKind
{
    EDIT_INSERTION,
    EDIT_DELETION,
    EDIT_LINE_ENDINGS, /* only the line endings of some lines, and the document's own */
} EditKind;

/*
 * One change, as recorded for undo. Owns all it holds.
 *
 * An insertion or a deletion has its text, with '\n' between lines, and the endings of the lines it covers: line_count is the
 * number of line breaks in the text plus one, and `endings` are those lines' endings after the insertion, or before the deletion,
 * so that undo and redo bring each of them back exactly.
 *
 * A change of line endings covers the lines position.line to position.line + line_count - 1: `endings` before it and
 * `new_endings` after it, and the document's own line ending (document_line_ending) before and after.
 */
typedef struct EditOperation
{
    EditKind kind;
    TextPosition position;
    rune *text;
    int length;
    LineEnding *endings;
    LineEnding *new_endings;
    int line_count;
    LineEnding line_ending_before;
    LineEnding line_ending_after;
} EditOperation;

/* An insertion or a deletion; `endings` has `line_count` entries (see above). */
EditOperation *edit_operation_new(EditKind kind, TextPosition position, const rune *text, int length, const LineEnding *endings,
                                  int line_count);
/* A change of the line endings of `line_count` lines from `first_line`, and of the document's own from `before` to `after`. */
EditOperation *edit_operation_new_line_endings(int first_line, const LineEnding *old_endings, const LineEnding *new_endings,
                                               int line_count, LineEnding before, LineEnding after);
void edit_operation_free(EditOperation *self);
/* Where an insertion's text ends; the position itself for a change of line endings. */
TextPosition edit_operation_end(const EditOperation *self);

#endif
