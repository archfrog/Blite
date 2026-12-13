#ifndef BLITE_TEXT_POSITION_H
#define BLITE_TEXT_POSITION_H

/* A place in a document: line and character index (not display column). */
typedef struct TextPosition
{
    int line;
    int index;
} TextPosition;

TextPosition text_position(int line, int index);
/* Where text inserted at `start` ends. */
TextPosition text_position_after_insertion(TextPosition start, const int *text, int length);
int text_position_compare(TextPosition a, TextPosition b);

#endif
