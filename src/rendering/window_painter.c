#include "window_painter.h"

#include <stdbool.h>
#include <stdlib.h>
#include <string.h>

#include "characters/display_width.h"
#include "color_attributes.h"
#include "core/file_names.h"
#include "editing/marked_block.h"
#include "editor_renderer.h"
#include "foundation/rune.h"
#include "foundation/string_builder.h"
#include "foundation/utf8.h"
#include "highlighting/syntax_highlighter.h"

void window_painter_paint_title_line(Editor *editor, const EditorWindow *window, bool is_current)
{
    rune line = is_current ? 0x2550 : 0x2500; /* ═ or ─ */
    screen_fill(editor->screen, window->x, window->y, window->width, line, is_current ? COLOR_CURRENT_TITLE : COLOR_TITLE);
}

/* The label as wide as `room` at most, with "…" at the end if it had to be cut; malloc'd. */
static char *shortened_label(const char *label, int room)
{
    StringBuilder result;
    sb_init(&result);
    if (room < 1)
    {
        return sb_take(&result);
    }
    bool is_cut = display_width_of_text(label) > room;
    int width = 0;
    size_t length = strlen(label);
    size_t position = 0;
    while (position < length)
    {
        rune character;
        int used = utf8_decode(label + position, length - position, &character, NULL);
        int character_width = display_width_of(character);
        if (is_cut && width + character_width > room - 1)
        {
            break;
        }
        sb_append_n(&result, label + position, (size_t)used);
        width += character_width;
        position += (size_t)used;
    }
    if (is_cut)
    {
        sb_append(&result, "…");
    }
    return sb_take(&result);
}

/*
 * The full path of the window's file in the middle of the title row, with "~" for the home folder (file_names_for_display), and
 * "*" after it if the buffer is modified. If the window is too narrow, the path is shortened (see file_names_shorten). A buffer
 * without a file shows its label, if it has one, and the asterisk.
 */
void window_painter_paint_title(Editor *editor, EditorWindow *window, bool is_current)
{
    unsigned char attribute = is_current ? COLOR_CURRENT_TITLE : COLOR_TITLE;
    Document *document = window->document;
    const char *path = document_full_path(document);
    bool modified = document_is_modified(document);
    if (path[0] == '\0' && document_label(document)[0] == '\0' && !modified)
    {
        return;
    }
    /* Room for the path: the window's width less a space on each side, the asterisk and a border character on each side. */
    int room = window->width - 4 - (modified ? 1 : 0);
    char *shortened = NULL;
    if (path[0] != '\0')
    {
        char *shown = file_names_for_display(path);
        shortened = file_names_shorten(shown, room);
        free(shown);
    }
    else
    {
        shortened = shortened_label(document_label(document), room);
    }
    StringBuilder label;
    sb_init(&label);
    sb_append_format(&label, " %s%s ", shortened, modified ? "*" : "");
    free(shortened);
    int width = display_width_of_text(sb_text(&label));
    int x = window->x + (window->width - width) / 2;
    if (x < window->x)
    {
        x = window->x;
    }
    screen_text(editor->screen, x, window->y, sb_text(&label), attribute, window->width);
    sb_free(&label);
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

/*
 * Draws a tab as spaces, or with --show-tabs as an arrow and then dots, in a color of their own. On a marked block, a search match
 * or a background from the syntax (such as that of trailing tabs), they keep the color of the text there.
 */
static void paint_tab(Editor *editor, const EditorWindow *window, int column, int width, int y, unsigned char attribute)
{
    bool is_shown = editor->settings->show_tabs;
    if (is_shown && attribute != COLOR_BLOCK && attribute != COLOR_SEARCH_MATCH &&
        !syntax_highlighter_has_background(editor->highlighter, attribute))
    {
        attribute = COLOR_TAB;
    }
    for (int k = 0; k < width; k++)
    {
        int x = column + k - window->left_column;
        if (x >= 0 && x < window->width)
        {
            rune character = !is_shown ? ' ' : k == 0 ? 0x2192 : 0xB7; /* → and · */
            screen_set(editor->screen, window->x + x, y, character, attribute);
        }
    }
}

static void paint_character(Editor *editor, EditorWindow *window, rune character, int column, int width, int x, int y,
                            unsigned char attribute)
{
    int left = window->left_column;
    int right = window->left_column + window->width;
    if (character == '\t')
    {
        paint_tab(editor, window, column, width, y, attribute);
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
    const RuneList *text = document_line(document, line);
    int left = window->left_column;
    int right = window->left_column + window->width;
    int column = 0;
    int last_x = -1;
    for (int i = 0; i < text->length; i++)
    {
        rune character = text->data[i];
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

/* A search match stays on top of the block, so that it is seen. */
static void paint_block_cell(Screen *screen, int x, int y)
{
    if (screen_attribute_at(screen, x, y) != COLOR_SEARCH_MATCH)
    {
        screen_set_attribute(screen, x, y, COLOR_BLOCK);
    }
}

static void paint_line_or_column_block(Editor *editor, EditorWindow *window, int line, int y, const MarkedBlock *block)
{
    if (!marked_block_covers_line(block, line))
    {
        return; /* Its lines below the end of the document are drawn as marked too, as in BRIEF. */
    }
    if (block->kind == MARK_LINE)
    {
        for (int x = 0; x < window->width; x++)
        {
            paint_block_cell(editor->screen, window->x + x, y);
        }
    }
    else if (block->kind == MARK_COLUMN)
    {
        for (int column = block->first_column; column <= block->last_column; column++)
        {
            if (column >= window->left_column && column < window->left_column + window->width)
            {
                paint_block_cell(editor->screen, window->x + column - window->left_column, y);
            }
        }
    }
}

/*
 * Draws the ruler (--ruler) on one row: the cell's own color with the ruler's background in 256 colors (`overlay`), or the ruler's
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

/*
 * Gives the row with the cursor the background of COLOR_CURRENT_LINE (`overlay`) over the window's whole width. A marked block,
 * the search highlight and backgrounds from the syntax stay on top, and the text keeps its colors. The cell at `skipped_x` is left
 * out (-1: none).
 */
static void paint_current_line(Editor *editor, const EditorWindow *window, int y, const char *overlay, int skipped_x)
{
    Screen *screen = editor->screen;
    if (skipped_x > window->x && screen_is_wide_right_half(screen, skipped_x, y))
    {
        skipped_x--;
    }
    for (int x = window->x; x < window->x + window->width; x++)
    {
        unsigned char attribute = screen_attribute_at(screen, x, y);
        if (x == skipped_x || attribute == COLOR_BLOCK || attribute == COLOR_SEARCH_MATCH ||
            syntax_highlighter_has_background(editor->highlighter, attribute))
        {
            continue;
        }
        if (attribute == COLOR_TEXT)
        {
            attribute = COLOR_CURRENT_LINE;
        }
        else
        {
            attribute = screen_add_overlay_attribute(screen, attribute, overlay, attribute);
        }
        screen_set_attribute(screen, x, y, attribute);
    }
}

void window_painter_paint_text(Editor *editor, EditorWindow *window, bool is_current)
{
    editor_window_clamp_to_document(window);
    int text_rows = editor_renderer_text_rows(editor->renderer, window);
    editor_window_scroll_to_cursor(window, text_rows);
    MarkedBlock block;
    bool has_block = is_current && marked_block_of(window, &block);
    StringBuilder ruler_overlay;
    sb_init(&ruler_overlay);
    bool has_overlay = ui_color_append_background(&editor->theme->ui_colors[COLOR_RULER], editor->color_depth, &ruler_overlay);
    StringBuilder line_overlay;
    sb_init(&line_overlay);
    bool has_line = is_current && editor->settings->highlight_line &&
                   ui_color_append_background(&editor->theme->ui_colors[COLOR_CURRENT_LINE], editor->color_depth, &line_overlay);
    /* Where the line crosses a ruler with the same background, that one cell keeps the text's, so that the ruler is still seen. */
    bool leaves_gap = has_line && editor->settings->ruler_column > 0 &&
                     strcmp(sb_text(&line_overlay), sb_text(&ruler_overlay)) == 0;
    int gap_x = leaves_gap ? window->x + editor->settings->ruler_column - 1 - window->left_column : -1;
    for (int row = 0; row < text_rows; row++)
    {
        int line = window->top_line + row;
        bool is_highlighted = has_line && line == window->cursor_line;
        int y = window->y + EDITOR_WINDOW_TITLE_ROWS + row;
        screen_fill(editor->screen, window->x, y, window->width, ' ', COLOR_TEXT);
        if (line < document_line_count(window->document))
        {
            paint_line(editor, window, line, y, has_block ? &block : NULL);
        }
        if (has_block)
        {
            paint_line_or_column_block(editor, window, line, y, &block);
        }
        if (is_highlighted)
        {
            paint_current_line(editor, window, y, sb_text(&line_overlay), gap_x);
        }
        if (editor->settings->ruler_column > 0 && !(is_highlighted && leaves_gap))
        {
            paint_ruler(editor, window, y, has_overlay ? sb_text(&ruler_overlay) : NULL);
        }
    }
    sb_free(&line_overlay);
    sb_free(&ruler_overlay);
}
