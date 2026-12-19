#include "status_bar.h"

#include <stdlib.h>

#include "characters/display_width.h"
#include "color_attributes.h"
#include "editing/marked_block.h"
#include "foundation/memory.h"
#include "foundation/string_builder.h"

void status_bar_init(StatusBar *status)
{
    status->message = mem_strdup("");
    status->is_error = 0;
}

void status_bar_free(StatusBar *status)
{
    free(status->message);
    status->message = NULL;
}

static void set_message(StatusBar *status, const char *message, int is_error)
{
    char *copy = mem_strdup(message);
    free(status->message);
    status->message = copy;
    status->is_error = is_error;
}

void status_bar_show(StatusBar *status, const char *message)
{
    set_message(status, message, 0);
}

void status_bar_show_error(StatusBar *status, const char *message)
{
    set_message(status, message, 1);
}

void status_bar_clear(StatusBar *status)
{
    set_message(status, "", 0);
}

int status_bar_has_message(const StatusBar *status)
{
    return status->message[0] != '\0';
}

/* "UTF-8", "UTF-8 BOM" or "Latin-1", then "LF", "CRLF" or "CR", then "RO" (read-only) or "RW". */
static void append_file_format(const Document *document, StringBuilder *output)
{
    if (document_is_latin1(document))
    {
        sb_append(output, "Latin-1");
    }
    else
    {
        sb_append(output, document_has_byte_order_mark(document) ? "UTF-8 BOM" : "UTF-8");
    }
    sb_append_char(output, ' ');
    sb_append(output, line_ending_name(document_line_ending(document)));
    sb_append(output, document_is_read_only(document) ? " RO" : " RW");
}

/*
 * The size of the marked block, if there is one, followed by two spaces: "lines x columns" for a column block, "N lines"
 * for a line block, "N chars" for the others. Nothing if nothing is marked.
 */
static void append_block_size(const EditorWindow *window, StringBuilder *output)
{
    MarkedBlock block;
    if (!marked_block_of(window, &block))
    {
        return;
    }
    int lines = marked_block_last_line(&block) - marked_block_first_line(&block) + 1;
    if (block.kind == MARK_COLUMN)
    {
        sb_append_format(output, "%d x %d", lines, block.last_column - block.first_column + 1);
    }
    else if (block.kind == MARK_LINE)
    {
        sb_append_format(output, "%d %s", lines, lines == 1 ? "line" : "lines");
    }
    else
    {
        long long count = marked_block_character_count(&block, window->document);
        sb_append_format(output, "%lld %s", count, count == 1 ? "char" : "chars");
    }
    sb_append(output, "  ");
}

void status_bar_draw(const StatusBar *status, Screen *screen, const EditorWindow *window, int insert_mode,
                     const KeystrokeRecorder *recorder)
{
    int y = screen_height(screen) - 1;
    int width = screen_width(screen);
    screen_fill(screen, 0, y, width, ' ', COLOR_STATUS);
    StringBuilder right;
    sb_init(&right);
    int flags = 0;
    if (!insert_mode)
    {
        sb_append(&right, "Ovr");
        flags++;
    }
    if (recorder->is_recording)
    {
        if (flags > 0)
        {
            sb_append_char(&right, ' ');
        }
        sb_append(&right, recorder->is_paused ? "Paused" : "Rec");
    }
    if (flags > 0 || recorder->is_recording)
    {
        sb_append_char(&right, ' ');
    }
    sb_append_char(&right, ' ');
    append_block_size(window, &right);
    sb_append(&right, document_is_modified(window->document) ? "* " : "  ");
    append_file_format(window->document, &right);
    sb_append_format(&right, "  Line: %-5d Col: %-4d ", window->cursor_line + 1, window->cursor_column + 1);
    int right_width = display_width_of_text(sb_text(&right));
    if (right_width < width)
    {
        screen_text(screen, width - right_width, y, sb_text(&right), COLOR_STATUS, right_width);
    }
    sb_free(&right);
    if (!status_bar_has_message(status))
    {
        return;
    }
    unsigned char attribute = status->is_error ? COLOR_ERROR : COLOR_STATUS;
    StringBuilder text;
    sb_init(&text);
    sb_append_char(&text, ' ');
    sb_append(&text, status->message);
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
