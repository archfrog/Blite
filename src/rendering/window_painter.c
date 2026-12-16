#include "window_painter.h"

#include <stdlib.h>
#include <string.h>

#include "characters/display_width.h"
#include "color_attributes.h"
#include "editing/marked_block.h"
#include "editor_renderer.h"
#include "foundation/string_builder.h"
#include "foundation/utf8.h"

/* "…" followed by the end of the label, at most max_width wide. */
static char *shorten_from_left(const char *label, int max_width)
{
    int length;
    int *characters = utf8_code_points(label, &length);
    int start = 0;
    for (;;)
    {
        char *rest = utf8_from_code_points(characters + start, length - start);
        int too_wide = display_width_of_text(rest) > max_width && start < length - 1;
        free(rest);
        if (!too_wide)
        {
            break;
        }
        start++;
    }
    StringBuilder result;
    sb_init(&result);
    sb_append(&result, "\xE2\x80\xA6");
    sb_append_code_points(&result, characters + start, length - start);
    free(characters);
    return sb_take(&result);
}

static void paint_title(Editor *editor, EditorWindow *window, int is_current)
{
    int border = is_current ? 0x2550 : 0x2500; /* ═ or ─ */
    unsigned char attribute = is_current ? COLOR_CURRENT_TITLE : COLOR_TITLE;
    screen_fill(editor->screen, window->x, window->y, window->width, border, attribute);
    Document *document = window->document;
    StringBuilder label;
    sb_init(&label);
    sb_append_char(&label, ' ');
    sb_append(&label, document_display_name(document));
    if (document_is_modified(document))
    {
        sb_append_char(&label, '*');
    }
    sb_append_char(&label, ' ');
    char *text = sb_take(&label);
    int width = display_width_of_text(text);
    if (width > window->width - 2)
    {
        char *shortened = shorten_from_left(text, window->width - 3);
        free(text);
        text = shortened;
        width = display_width_of_text(text);
    }
    int x = window->x + (window->width - width) / 2;
    if (x < window->x)
    {
        x = window->x;
    }
    screen_text(editor->screen, x, window->y, text, attribute, window->width);
    free(text);
}

static unsigned char color_of(const Editor *editor, Document *document, int line, int index, const unsigned char *syntax_colors,
                              const MarkedBlock *block)
{
    unsigned char attribute = COLOR_TEXT;
    if (syntax_colors != NULL && syntax_colors[index] != 0)
    {
        attribute = syntax_colors[index];
    }
    if (block != NULL && marked_block_contains_character(block, line, index))
    {
        attribute = COLOR_BLOCK;
    }
    if (editor->has_highlight && match_highlight_covers(&editor->highlight, document, line, index))
    {
        attribute = COLOR_SEARCH_MATCH;
    }
    return attribute;
}

static void paint_character(Editor *editor, EditorWindow *window, int character, int column, int width, int x, int y,
                            unsigned char attribute)
{
    int left = window->left_column;
    int right = window->left_column + window->width;
    if (character == '\t')
    {
        for (int k = 0; k < width; k++)
        {
            int cell = column + k;
            if (cell >= left && cell < right)
            {
                screen_set(editor->screen, window->x + cell - left, y, ' ', attribute);
            }
        }
    }
    else if (character < 32 || character == 0x7F)
    {
        /* Control characters are shown as their letter in a highlight color. */
        if (attribute == COLOR_TEXT)
        {
            attribute = COLOR_CONTROL_CHARACTER;
        }
        screen_set(editor->screen, x, y, '@' + (character & 0x3F), attribute);
    }
    else if (width == 2 && (column < left || column + 2 > right))
    {
        /* Half of a wide character is cut off by the window edge. */
        screen_set(editor->screen, x > window->x ? x : window->x, y, ' ', attribute);
    }
    else
    {
        screen_set(editor->screen, x, y, character, attribute);
    }
}

static void paint_line(Editor *editor, EditorWindow *window, int line, int y, const MarkedBlock *block)
{
    Document *document = window->document;
    unsigned char *syntax_colors = syntax_highlighter_colors_of_line(editor->highlighter, document, line);
    const IntList *text = document_line(document, line);
    int left = window->left_column;
    int right = window->left_column + window->width;
    int column = 0;
    int last_x = -1;
    for (int i = 0; i < text->length; i++)
    {
        int character = text->data[i];
        int width = display_width_at(character, column, document_tab_width(document));
        unsigned char attribute = color_of(editor, document, line, i, syntax_colors, block);
        if (width == 0)
        {
            if (last_x >= 0)
            {
                screen_add_combining(editor->screen, last_x, y, character);
            }
            continue;
        }
        if (column + width > left && column < right)
        {
            int x = window->x + column - left;
            paint_character(editor, window, character, column, width, x, y, attribute);
            last_x = x;
        }
        column += width;
        if (column >= right)
        {
            break;
        }
    }
    free(syntax_colors);
}

static void paint_line_or_column_block(Editor *editor, EditorWindow *window, int line, int y, const MarkedBlock *block)
{
    if (line < marked_block_first_line(block) || line > marked_block_last_line(block))
    {
        return;
    }
    if (block->kind == MARK_LINE)
    {
        for (int x = 0; x < window->width; x++)
        {
            screen_set_attribute(editor->screen, window->x + x, y, COLOR_BLOCK);
        }
    }
    else if (block->kind == MARK_COLUMN)
    {
        for (int column = block->first_column; column <= block->last_column; column++)
        {
            if (column >= window->left_column && column < window->left_column + window->width)
            {
                screen_set_attribute(editor->screen, window->x + column - window->left_column, y, COLOR_BLOCK);
            }
        }
    }
}

/*
 * Draws the ruler (-r) on one row: the cell's own color with the ruler's background in 256 colors (`overlay`), or the ruler's
 * color when `overlay` is NULL. A marked block and the search highlight stay on top.
 */
static void paint_ruler(Editor *editor, EditorWindow *window, int y, const char *overlay)
{
    int column = editor->settings->ruler_column - 1;
    if (column < window->left_column || column >= window->left_column + window->width)
    {
        return;
    }
    Screen *screen = editor->screen;
    int x = window->x + column - window->left_column;
    if (x > window->x && screen_is_wide_right_half(screen, x, y))
    {
        x--;
    }
    unsigned char attribute = screen_attribute_at(screen, x, y);
    if (attribute == COLOR_BLOCK || attribute == COLOR_SEARCH_MATCH)
    {
        return;
    }
    if (overlay == NULL || attribute == COLOR_TEXT)
    {
        attribute = COLOR_RULER;
    }
    else
    {
        attribute = screen_add_overlay_attribute(screen, attribute, overlay, COLOR_RULER);
    }
    screen_set_attribute(screen, x, y, attribute);
}

void window_painter_paint(Editor *editor, EditorWindow *window, int is_current)
{
    editor_window_clamp_to_document(window);
    int text_rows = editor_renderer_text_rows(editor->renderer, window);
    editor_window_scroll_to_cursor(window, text_rows);
    int title_rows = editor_renderer_title_rows(editor->renderer);
    if (title_rows > 0)
    {
        paint_title(editor, window, is_current);
    }
    MarkedBlock block;
    int has_block = is_current && marked_block_of(window, &block);
    StringBuilder ruler_overlay;
    sb_init(&ruler_overlay);
    int has_overlay = ui_color_append_background(&editor->theme->ui_colors[COLOR_RULER], editor->color_depth, &ruler_overlay);
    for (int row = 0; row < text_rows; row++)
    {
        int line = window->top_line + row;
        int y = window->y + title_rows + row;
        screen_fill(editor->screen, window->x, y, window->width, ' ', COLOR_TEXT);
        if (line < document_line_count(window->document))
        {
            paint_line(editor, window, line, y, has_block ? &block : NULL);
            if (has_block)
            {
                paint_line_or_column_block(editor, window, line, y, &block);
            }
        }
        if (editor->settings->ruler_column > 0)
        {
            paint_ruler(editor, window, y, has_overlay ? sb_text(&ruler_overlay) : NULL);
        }
    }
    sb_free(&ruler_overlay);
}
