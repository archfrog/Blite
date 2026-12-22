#include "help_viewer.h"

#include <stdlib.h>
#include <string.h>

#include "characters/character_class.h"
#include "foundation/memory.h"
#include "foundation/string_builder.h"
#include "foundation/utf8.h"
#include "help/help_layout.h"
#include "popup_list.h"
#include "rendering/color_attributes.h"
#include "rendering/editor_renderer.h"
#include "terminals/key_names.h"

/* The popup is as wide as the screen allows, up to this, as BRIEF's was on an 80-column screen. */
#define MAX_WIDTH 80
/* The fewest rows of text the popup has, so that a short topic still looks like a page. */
#define MIN_ROWS 3
/* The pages Backspace can go back to; older ones are forgotten. */
#define HISTORY_DEPTH 64

/* A topic as it was left: scrolled to `top`, with link `link` selected (-1: none). */
typedef struct HelpPlace
{
    HelpTopic topic;
    int top;
    int link;
} HelpPlace;

struct HelpViewer
{
    Editor *editor;
    const Manual *manual; /* while a topic is shown */
    HelpLayout layout;
    int layout_width; /* the width `layout` was made for, or 0 to make it again */
    HelpPlace here;
    HelpPlace history[HISTORY_DEPTH];
    int history_count;
    char *message; /* owned; shown on the status line until the next key, or NULL */
};

/* Where the popup is on the screen. */
typedef struct HelpFrame
{
    int x;
    int y;
    int width;
    int height;
    int rows;       /* of text */
    int text_width; /* in cells */
} HelpFrame;

HelpViewer *help_viewer_new(Editor *editor)
{
    HelpViewer *self = mem_zalloc(sizeof(HelpViewer));
    self->editor = editor;
    help_layout_init(&self->layout);
    return self;
}

void help_viewer_free(HelpViewer *self)
{
    if (self == NULL)
    {
        return;
    }
    help_layout_free(&self->layout);
    free(self->message);
    free(self);
}

static void show_message(HelpViewer *self, const char *message)
{
    free(self->message);
    self->message = mem_strdup(message);
}

/* The popup at its largest: as wide as the screen allows, up to MAX_WIDTH, and as tall as the screen but for two rows. */
static HelpFrame frame_of(const Screen *screen)
{
    int screen_w = screen_width(screen);
    int screen_h = screen_height(screen);
    HelpFrame frame;
    frame.width = screen_w - 4 < MAX_WIDTH ? screen_w - 4 : MAX_WIDTH;
    frame.height = screen_h - 4;
    frame.x = (screen_w - frame.width) / 2;
    frame.y = (screen_h - 1 - frame.height) / 2;
    frame.rows = frame.height - 2;
    frame.text_width = frame.width - 4;
    return frame;
}

/* Makes the popup no taller than the topic's `line_count` lines need (at least MIN_ROWS), centered again on the screen. */
static void fit_height(HelpFrame *frame, int line_count, int screen_h)
{
    int rows = line_count > MIN_ROWS ? line_count : MIN_ROWS;
    if (rows < frame->rows)
    {
        frame->rows = rows;
        frame->height = rows + 2;
        frame->y = (screen_h - 1 - frame->height) / 2;
    }
}

static void lay_out(HelpViewer *self, int width)
{
    if (self->layout_width == width)
    {
        return;
    }
    const MarkdownPage *page = manual_page(self->manual, self->here.topic.page);
    help_layout_build(&self->layout, page, self->here.topic.first, self->here.topic.end, width, true);
    self->layout_width = width;
    if (self->here.link >= self->layout.link_count)
    {
        self->here.link = -1;
    }
}

static unsigned char attribute_of(TextStyle style)
{
    switch (style)
    {
        case TEXT_CODE:
            return COLOR_HELP_CODE;
        case TEXT_STRONG:
        case TEXT_EMPHASIS:
            return COLOR_HELP_HEADING;
        case TEXT_LINK:
            return COLOR_HELP_LINK;
        default:
            return COLOR_POPUP;
    }
}

static void draw_line(HelpViewer *self, Screen *screen, const HelpFrame *frame, int row)
{
    int index = self->here.top + row;
    if (index >= self->layout.line_count)
    {
        return;
    }
    const HelpLine *line = &self->layout.lines[index];
    unsigned char *colors = mem_alloc((size_t)(line->text.length > 0 ? line->text.length : 1));
    for (int i = 0; i < line->text.length; i++)
    {
        colors[i] = attribute_of((TextStyle)line->styles.data[i]);
    }
    for (int p = 0; p < self->layout.piece_count; p++)
    {
        const HelpLinkPiece *piece = &self->layout.pieces[p];
        if (piece->line == index && piece->link == self->here.link)
        {
            memset(colors + piece->start, COLOR_POPUP_SELECTION, (size_t)piece->length);
        }
    }
    char *text = utf8_from_code_points(line->text.data, line->text.length);
    screen_colored_text(screen, frame->x + 2, frame->y + 1 + row, text, colors, line->text.length, COLOR_POPUP,
                        frame->text_width);
    free(text);
    free(colors);
}

static void draw(HelpViewer *self, const HelpFrame *frame)
{
    Editor *editor = self->editor;
    Screen *screen = editor->screen;
    editor_renderer_draw_all(editor->renderer);
    char *title = manual_topic_title(self->manual, self->here.topic);
    popup_list_draw_frame(screen, frame->x, frame->y, frame->width, frame->height, title, COLOR_POPUP, COLOR_POPUP);
    free(title);
    for (int row = 0; row < frame->rows; row++)
    {
        draw_line(self, screen, frame, row);
    }
    const char *hint = " Keypad \xE2\x88\x92 menu, Alt+H keys, Esc to exit help ";
    int hint_width = utf8_length(hint);
    if (hint_width + 4 <= frame->width)
    {
        screen_text(screen, frame->x + (frame->width - hint_width) / 2, frame->y + frame->height - 1, hint, COLOR_POPUP,
                    hint_width);
    }
    if (self->here.top > 0)
    {
        screen_set(screen, frame->x + frame->width - 3, frame->y, 0x25B2, COLOR_POPUP); /* ▲ */
    }
    if (self->here.top + frame->rows < self->layout.line_count)
    {
        screen_set(screen, frame->x + frame->width - 3, frame->y + frame->height - 1, 0x25BC, COLOR_POPUP); /* ▼ */
    }
    int screen_w = screen_width(screen);
    int screen_h = screen_height(screen);
    const char *status = self->message != NULL
                             ? self->message
                             : "\xE2\x86\x91\xE2\x86\x93 PgUp PgDn scroll   Tab link   Enter follow   Bksp back   Esc close";
    screen_fill(screen, 0, screen_h - 1, screen_w, ' ', COLOR_STATUS);
    screen_text(screen, 1, screen_h - 1, status, COLOR_STATUS, screen_w - 2);
    screen_set_cursor_visible(screen, 0);
    screen_flush(screen, editor->terminal);
}

static void scroll_to_link(HelpViewer *self, int rows)
{
    const HelpLinkPiece *piece = help_layout_first_piece(&self->layout, self->here.link);
    if (piece == NULL)
    {
        return;
    }
    if (piece->line < self->here.top)
    {
        self->here.top = piece->line;
    }
    else if (piece->line >= self->here.top + rows)
    {
        self->here.top = piece->line - rows + 1;
    }
}

/* Tab and Shift+Tab: the next or the previous link, or with none selected, the first or the last one that can be seen. */
static void select_link(HelpViewer *self, int direction, int rows)
{
    int count = self->layout.link_count;
    if (count == 0)
    {
        show_message(self, "This page has no links.");
        return;
    }
    if (self->here.link >= 0)
    {
        self->here.link = (self->here.link + direction + count) % count;
    }
    else
    {
        int chosen = direction > 0 ? 0 : count - 1;
        for (int link = 0; link < count; link++)
        {
            int candidate = direction > 0 ? link : count - 1 - link;
            int line = help_layout_first_piece(&self->layout, candidate)->line;
            bool is_seen = line >= self->here.top && line < self->here.top + rows;
            if (is_seen)
            {
                chosen = candidate;
                break;
            }
        }
        self->here.link = chosen;
    }
    scroll_to_link(self, rows);
}

static void go_to(HelpViewer *self, HelpTopic topic)
{
    if (self->history_count == HISTORY_DEPTH)
    {
        memmove(self->history, self->history + 1, sizeof(HelpPlace) * (HISTORY_DEPTH - 1));
        self->history_count--;
    }
    self->history[self->history_count++] = self->here;
    self->here.topic = topic;
    self->here.top = 0;
    self->here.link = -1;
    self->layout_width = 0;
}

static void follow_link(HelpViewer *self)
{
    if (self->here.link < 0)
    {
        show_message(self, "Select a link with Tab first.");
        return;
    }
    const char *target = self->layout.links[self->here.link];
    HelpTopic topic;
    if (manual_resolve_link(self->manual, self->here.topic.page, target, &topic))
    {
        go_to(self, topic);
        return;
    }
    StringBuilder message;
    sb_init(&message);
    bool is_outside = strstr(target, "://") != NULL || strncmp(target, "mailto:", 7) == 0;
    sb_append_format(&message, is_outside ? "This link leads out of the help: %s" : "This link leads nowhere: %s", target);
    show_message(self, sb_text(&message));
    sb_free(&message);
}

static void key_lines(void *context, StringList *items)
{
    const StringList *keys = context;
    for (int i = 0; i < keys->length; i++)
    {
        strlist_add(items, keys->data[i]);
    }
}

static PopupResponse close_on_enter(void *context, const InputEvent *input, int selection)
{
    (void)context;
    return popup_response(input->key == KEY_ENTER, selection);
}

/* Alt+H: the keys of the topic's "keys:" comments, as BRIEF listed the keys of a help page's commands. */
static void show_keys(HelpViewer *self)
{
    const MarkdownPage *page = manual_page(self->manual, self->here.topic.page);
    StringList keys;
    strlist_init(&keys);
    for (int i = self->here.topic.first; i < self->here.topic.end; i++)
    {
        const MarkdownBlock *block = markdown_page_block(page, i);
        for (int k = 0; k < block->keys.length; k++)
        {
            strlist_add_owned(&keys, key_names_display_name(block->keys.data[k]));
        }
    }
    if (keys.length == 0)
    {
        show_message(self, "This page describes no keys of its own.");
    }
    else
    {
        popup_list_show(self->editor->popup, "Keys", key_lines, 0, "\xE2\x86\x91\xE2\x86\x93 scroll   Esc close", close_on_enter,
                        &keys, NULL);
    }
    strlist_free(&keys);
}

HelpViewerExit help_viewer_show(HelpViewer *self, const Manual *manual, HelpTopic topic)
{
    self->manual = manual;
    self->here.topic = topic;
    self->here.top = 0;
    self->here.link = -1;
    self->history_count = 0;
    self->layout_width = 0;
    HelpViewerExit result = HELP_VIEWER_CLOSE;
    for (;;)
    {
        HelpFrame frame = frame_of(self->editor->screen);
        if (frame.width < 24 || frame.height < 6)
        {
            status_bar_show(&self->editor->status, "The screen is too small for the help.");
            break;
        }
        lay_out(self, frame.text_width);
        fit_height(&frame, self->layout.line_count, screen_height(self->editor->screen));
        int last_top = self->layout.line_count - frame.rows;
        self->here.top = clamp(self->here.top, 0, last_top > 0 ? last_top : 0);
        draw(self, &frame);
        free(self->message);
        self->message = NULL;
        InputEvent input = input_queue_next(&self->editor->input);
        if (!input_event_is_key(&input))
        {
            input_event_dispose(&input);
            continue;
        }
        char name[48];
        input_event_name(&input, name, sizeof(name));
        bool is_done = false;
        if (strcmp(name, "Up") == 0)
        {
            self->here.top--;
        }
        else if (strcmp(name, "Down") == 0)
        {
            self->here.top++;
        }
        else if (strcmp(name, "PgUp") == 0)
        {
            self->here.top -= frame.rows;
        }
        else if (strcmp(name, "PgDn") == 0)
        {
            self->here.top += frame.rows;
        }
        else if (strcmp(name, "Home") == 0 || strcmp(name, "C-PgUp") == 0)
        {
            self->here.top = 0;
        }
        else if (strcmp(name, "End") == 0 || strcmp(name, "C-PgDn") == 0)
        {
            self->here.top = self->layout.line_count;
        }
        else if (strcmp(name, "Tab") == 0 || strcmp(name, "S-Tab") == 0)
        {
            select_link(self, strcmp(name, "Tab") == 0 ? 1 : -1, frame.rows);
        }
        else if (strcmp(name, "Enter") == 0)
        {
            follow_link(self);
        }
        else if (strcmp(name, "Bksp") == 0 && self->history_count > 0)
        {
            self->here = self->history[--self->history_count];
            self->layout_width = 0;
        }
        else if (strcmp(name, "Bksp") == 0 || strcmp(name, "Pad-") == 0)
        {
            result = HELP_VIEWER_MENU;
            is_done = true;
        }
        else if (strcmp(name, "M-h") == 0)
        {
            show_keys(self);
        }
        else if (strcmp(name, "Esc") == 0)
        {
            is_done = true;
        }
        input_event_dispose(&input);
        if (is_done)
        {
            break;
        }
    }
    self->manual = NULL;
    return result;
}
