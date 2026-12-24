#ifndef BLITE_CURSOR_COMMANDS_H
#define BLITE_CURSOR_COMMANDS_H

#include "core/editor.h"

/* Cursor movement: arrows (keeping the column), Home/End (1, 2, 3 presses), pages, words, scrolling, Go to line. */
typedef struct CursorCommands
{
    Editor *editor;
    int home_presses;
    int end_presses;
} CursorCommands;

CursorCommands *cursor_commands_new(Editor *editor);
void cursor_commands_free(CursorCommands *self);
void cursor_commands_register(CursorCommands *self, Keymap *keymap);

void cursor_up(void *context);
void cursor_down(void *context);
void cursor_left(void *context);
void cursor_right(void *context);
void cursor_home(void *context);
void cursor_end(void *context);
void cursor_top_of_window(void *context);
void cursor_end_of_window(void *context);
void cursor_top_of_buffer(void *context);
void cursor_end_of_buffer(void *context);
void cursor_left_side_of_window(void *context);
void cursor_right_side_of_window(void *context);
void cursor_page_down(void *context);
void cursor_page_up(void *context);
void cursor_scroll_buffer_down(void *context);
void cursor_scroll_buffer_up(void *context);
void cursor_line_to_top(void *context);
void cursor_line_to_bottom(void *context);
void cursor_center_line(void *context);
void cursor_next_word(void *context);
void cursor_previous_word(void *context);
/*
 * Alt+Right: on an opening bracket, to the bracket that closes it; elsewhere to the closing bracket of the pair the cursor
 * is in (see bracket_matcher.h).
 */
void cursor_next_bracket(void *context);
/* Alt+Left: as cursor_next_bracket, backward to the opening bracket. */
void cursor_previous_bracket(void *context);
/* Alt+G: asks for a line number and goes there (cursor_go_to_line_number). */
void cursor_go_to_line(void *context);
/*
 * Goes to the line numbered `text` (from 1; blanks around the number are allowed). A line past the end of the document goes to the
 * last line, and says so; anything that isn't a line number says "Invalid number specified.", as in BRIEF, and moves nothing. An
 * empty (or blank) `text` does nothing, as Esc at the prompt.
 */
void cursor_go_to_line_number(Editor *editor, const char *text);

#endif
