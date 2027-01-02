#include "status_bar.h"

#include <stdlib.h>
#include <string.h>

#include "characters/display_width.h"
#include "color_attributes.h"
#include "editing/marked_block.h"
#include "foundation/memory.h"
#include "foundation/string_builder.h"
#include "highlighting/syntax_title.h"

void status_bar_init(StatusBar *self)
{
    self->message = mem_strdup("");
    self->is_error = false;
}

void status_bar_free(StatusBar *self)
{
    free(self->message);
    self->message = NULL;
}

static void set_message(StatusBar *self, const char *message, bool is_error)
{
    char *copy = mem_strdup(message);
    free(self->message);
    self->message = copy;
    self->is_error = is_error;
}

void status_bar_show(StatusBar *self, const char *message)
{
    set_message(self, message, false);
}

void status_bar_show_error(StatusBar *self, const char *message)
{
    set_message(self, message, true);
}

void status_bar_clear(StatusBar *self)
{
    set_message(self, "", false);
}

bool status_bar_has_message(const StatusBar *self)
{
    return self->message[0] != '\0';
}

int status_bar_path_room(const Screen *screen, const char *other_text)
{
    int room = screen_width(screen) - 2 - display_width_of_text(other_text); /* the spaces before and after the message */
    return room > STATUS_BAR_PATH_MIN_WIDTH ? room : STATUS_BAR_PATH_MIN_WIDTH;
}

/* Appends a field and the two spaces that follow every field. */
static void append_field(StringBuilder *output, const char *text)
{
    sb_append(output, text);
    sb_append(output, "  ");
}

/* The syntax that colors the text ("Markdown"); nothing if there is none, or only the one for unknown files. */
static void append_syntax(StringBuilder *output, const char *syntax_name)
{
    if (strcmp(syntax_name, "none") == 0 || strcmp(syntax_name, "default") == 0)
        return;
    char *title = syntax_title(syntax_name);
    append_field(output, title);
    free(title);
}

static const char *encoding_name(const Document *document)
{
    if (document_is_latin1(document))
        return "Latin-1";
    return document_has_byte_order_mark(document) ? "UTF-8 BOM" : "UTF-8";
}

/*
 * The size of the marked block, if there is one: "Size: lines x characters" for a column block, "Size: characters" for the
 * others. Nothing if nothing is marked.
 */
static void append_block_size(const EditorWindow *window, StringBuilder *output)
{
    MarkedBlock block;
    if (!marked_block_of(window, &block))
        return;
    if (block.kind == MARK_COLUMN)
    {
        sb_append_format(output, "Size: %d x %d  ", marked_block_line_count(&block), block.last_column - block.first_column + 1);
        return;
    }
    sb_append_format(output, "Size: %lld  ", marked_block_character_count(&block, window->document));
}

/* The fields on the right, in order, the help's one if `shows_help`; see status_bar.h. */
static void append_fields(const EditorWindow *window, const char *syntax_name, bool insert_mode, const KeystrokeRecorder *recorder,
                          bool shows_help, StringBuilder *output)
{
    const Document *document = window->document;
    if (shows_help)
        append_field(output, "Alt+H=Help");
    if (!insert_mode)
        append_field(output, "Ovr");
    if (recorder->is_recording)
        append_field(output, recorder->is_paused ? "Paused" : "Rec");
    append_syntax(output, syntax_name);
    append_field(output, encoding_name(document));
    append_field(output, document_line_ending_name(document)); /* MIXED when the lines have several kinds */
    append_field(output, document_is_read_only(document) ? "RO" : "RW");
    append_block_size(window, output);
    sb_append_format(output, "Line: %d  ", window->cursor_line + 1);
    sb_append_format(output, "Char: %d  ", window->cursor_column + 1);
}

void status_bar_draw(const StatusBar *self, Screen *screen, const EditorWindow *window, const char *syntax_name,
                     bool insert_mode, const KeystrokeRecorder *recorder)
{
    int y = screen_height(screen) - 1;
    int width = screen_width(screen);
    screen_fill(screen, 0, y, width, ' ', COLOR_STATUS);
    StringBuilder right;
    sb_init(&right);
    append_fields(window, syntax_name, insert_mode, recorder, true, &right);
    int right_width = display_width_of_text(sb_text(&right));
    if (right_width >= width)
    {
        /* Too narrow for all the fields: leave out the help's, a reminder only. */
        sb_clear(&right);
        append_fields(window, syntax_name, insert_mode, recorder, false, &right);
        right_width = display_width_of_text(sb_text(&right));
    }
    if (right_width >= width)
    {
        /* Still too narrow: leave out the syntax too, which is the longest and the least needed of the others. */
        sb_clear(&right);
        append_fields(window, "none", insert_mode, recorder, false, &right);
        right_width = display_width_of_text(sb_text(&right));
    }
    if (right_width < width)
        screen_text(screen, width - right_width, y, sb_text(&right), COLOR_STATUS, right_width);
    sb_free(&right);
    if (!status_bar_has_message(self))
        return;
    unsigned char attribute = self->is_error ? COLOR_ERROR : COLOR_STATUS;
    StringBuilder text;
    sb_init(&text);
    sb_append_char(&text, ' ');
    sb_append(&text, self->message);
    sb_append_char(&text, ' ');
    int max_width = width - right_width;
    if (display_width_of_text(sb_text(&text)) > max_width)
    {
        /* A long message takes the whole line. */
        max_width = width;
        screen_fill(screen, 0, y, width, ' ', COLOR_STATUS);
    }
    screen_text(screen, 0, y, sb_text(&text), attribute, max_width);
    sb_free(&text);
}
