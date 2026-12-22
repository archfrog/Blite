#ifndef BLITE_JOINED_TEXT_H
#define BLITE_JOINED_TEXT_H

#include "documents/document.h"
#include "documents/text_position.h"
#include "foundation/rune.h"

/*
 * A document's lines joined with '\n' into one array of code points, so that
 * patterns can match across lines. Offsets are code point indexes.
 */
typedef struct JoinedText
{
    rune *text;
    int length;
    int *line_starts;
    int line_count;
    int document_id;
    int version;
} JoinedText;

JoinedText *joined_text_new(Document *document);
void joined_text_free(JoinedText *self);
int joined_text_line_start(const JoinedText *self, int line);
int joined_text_line_end(const JoinedText *self, int line);
int joined_text_line_at(const JoinedText *self, int offset);
TextPosition joined_text_position_at(const JoinedText *self, int offset);
int joined_text_offset_of(const JoinedText *self, TextPosition position);

#endif
