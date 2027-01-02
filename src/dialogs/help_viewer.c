#include "help_viewer.h"

#include <stdlib.h>
#include <string.h>

#include "characters/character_class.h"
#include "characters/display_width.h"
#include "dialogs/keys_popup.h"
#include "foundation/memory.h"
#include "foundation/string_builder.h"
#include "foundation/utf8.h"
#include "help/help_layout.h"
#include "popup_list.h"
#include "rendering/color_attributes.h"
#include "rendering/editor_renderer.h"

/* The keys the status line lists while a help page is shown. */
static const char *const keys_hint =
    "\xE2\x86\x91\xE2\x86\x93=scroll  Tab=link  Enter=follow  Bksp=back  Keypad \xE2\x88\x92=menu  Esc=back";

/*
 * The popup is as wide as the screen allows, up to this, as BRIEF's was on an 80-column screen; wider only for a table or code
 * that needs it, up to the screen's width but for two columns on each side, and then all its text is wrapped to that width.
 */
#define MAX_WIDTH 80
/* The columns on each side of the popup, and from its sides to the text. */
#define SCREEN_MARGIN 2
#define TEXT_MARGIN 2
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
    int layout_width;      /* the text width `layout` was asked for, or 0 to make it again */
    int layout_wide_width; /* the widest it could be, for tables and code */
    int layout_text_width; /* the width it was made at: layout_width, or wider for a table or code */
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
        return;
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
    frame.width = screen_w - 2 * SCREEN_MARGIN < MAX_WIDTH ? screen_w - 2 * SCREEN_MARGIN : MAX_WIDTH;
    frame.height = screen_h - 4;
    frame.x = (screen_w - frame.width) / 2;
    frame.y = (screen_h - 1 - frame.height) / 2;
    frame.rows = frame.height - 2;
    frame.text_width = frame.width - 2 * TEXT_MARGIN;
    return frame;
}

/* The widest text the popup can hold, for tables and code: as wide as the screen but for the margins. */
static int wide_text_width(const Screen *screen)
{
    return screen_width(screen) - 2 * SCREEN_MARGIN - 2 * TEXT_MARGIN;
}

/* Makes the popup as wide as the layout's text, if that is wider (a table or code), centered again on the screen. */
static void fit_width(HelpFrame *frame, int text_width, int screen_w)
{
    if (text_width <= frame->text_width)
        return;
    frame->text_width = text_width;
    frame->width = text_width + 2 * TEXT_MARGIN;
    frame->x = (screen_w - frame->width) / 2;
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

/*
 * Lays out the topic at `width`, with tables and code at up to `wide_width`. When one of them is wider than `width`, the popup
 * will be as wide as it, so everything is laid out again at that width, the text wrapped to it too.
 */
static void lay_out(HelpViewer *self, int width, int wide_width)
{
    if (self->layout_width == width && self->layout_wide_width == wide_width)
        return;
    const MarkdownPage *page = manual_page(self->manual, self->here.topic.page);
    help_layout_build(&self->layout, page, self->here.topic.first, self->here.topic.end, width, wide_width, true);
    int widest = help_layout_widest(&self->layout);
    self->layout_text_width = width;
    if (widest > width)
    {
        help_layout_build(&self->layout, page, self->here.topic.first, self->here.topic.end, widest, widest, true);
        self->layout_text_width = widest;
    }
    self->layout_width = width;
    self->layout_wide_width = wide_width;
    if (self->here.link >= self->layout.link_count)
        self->here.link = -1;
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
        return;
    const HelpLine *line = &self->layout.lines[index];
    unsigned char *colors = mem_alloc((size_t)(line->text.length > 0 ? line->text.length : 1));
    for (int i = 0; i < line->text.length; i++)
        colors[i] = attribute_of((TextStyle)line->styles.data[i]);
    for (int p = 0; p < self->layout.piece_count; p++)
    {
        const HelpLinkPiece *piece = &self->layout.pieces[p];
        if (piece->line == index && piece->link == self->here.link)
            memset(colors + piece->start, COLOR_POPUP_SELECTION, (size_t)piece->length);
    }
    char *text = utf8_from_code_points(line->text.data, line->text.length);
    screen_colored_text(screen, frame->x + 2, frame->y + 1 + row, text, colors, line->text.length, COLOR_POPUP,
                        frame->text_width);
    free(text);
    free(colors);
}

/*
 * The topic's keys, from the manual's "keys:" comments, in the frame's bottom border, so that they never go out of date; cut short
 * with "…" when the screen is too narrow for them (--check-manual keeps them within MANUAL_KEYS_MAX_WIDTH).
 */
static void draw_keys(HelpViewer *self, Screen *screen, const HelpFrame *frame)
{
    char *keys = manual_topic_keys(self->manual, self->here.topic);
    if (keys == NULL)
        return;
    int room = frame->width - 8; /* the corners, a space on each side, and the scroll arrow with its spaces */
    if (room < 1)
    {
        free(keys);
        return;
    }
    int width = display_width_of_text(keys);
    int shown = width <= room ? width : room;
    int x = frame->x + (frame->width - shown - 2) / 2;
    int y = frame->y + frame->height - 1;
    screen_set(screen, x, y, ' ', COLOR_POPUP);
    if (width <= room)
    {
        screen_text(screen, x + 1, y, keys, COLOR_POPUP, shown);
    }
    else
    {
        screen_text(screen, x + 1, y, keys, COLOR_POPUP, room - 1);
        screen_set(screen, x + room, y, 0x2026, COLOR_POPUP); /* … */
    }
    screen_set(screen, x + shown + 1, y, ' ', COLOR_POPUP);
    free(keys);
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
        draw_line(self, screen, frame, row);
    draw_keys(self, screen, frame);
    if (self->here.top > 0)
        screen_set(screen, frame->x + frame->width - 3, frame->y, 0x25B2, COLOR_POPUP); /* ▲ */
    if (self->here.top + frame->rows < self->layout.line_count)
        screen_set(screen, frame->x + frame->width - 3, frame->y + frame->height - 1, 0x25BC, COLOR_POPUP); /* ▼ */
    int screen_w = screen_width(screen);
    int screen_h = screen_height(screen);
    const char *status = self->message != NULL ? self->message : keys_hint;
    screen_fill(screen, 0, screen_h - 1, screen_w, ' ', COLOR_STATUS);
    screen_text(screen, 1, screen_h - 1, status, COLOR_STATUS, screen_w - 2);
    screen_set_cursor_visible(screen, 0);
    screen_flush(screen, editor->terminal);
}

static void scroll_to_link(HelpViewer *self, int rows)
{
    const HelpLinkPiece *piece = help_layout_first_piece(&self->layout, self->here.link);
    if (piece == NULL)
        return;
    if (piece->line < self->here.top)
        self->here.top = piece->line;
    else if (piece->line >= self->here.top + rows)
        self->here.top = piece->line - rows + 1;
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

HelpViewerExit help_viewer_show(HelpViewer *self, const Manual *manual, HelpTopic topic)
{
    self->manual = manual;
    self->here.topic = topic;
    self->here.top = 0;
    self->here.link = -1;
    self->history_count = 0;
    self->layout_width = 0;
    HelpViewerExit result = HELP_VIEWER_BACK;
    for (;;)
    {
        HelpFrame frame = frame_of(self->editor->screen);
        if (frame.width < 24 || frame.height < 6)
        {
            status_bar_show_error(&self->editor->status, "The screen is too small for the help.");
            result = HELP_VIEWER_CLOSE;
            break;
        }
        lay_out(self, frame.text_width, wide_text_width(self->editor->screen));
        fit_width(&frame, self->layout_text_width, screen_width(self->editor->screen));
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
        else if (strcmp(name, "Esc") == 0)
        {
            is_done = true;
        }
        else if (keys_popup_is_key(&input))
        {
            keys_popup_show(self->editor, keys_hint);
        }
        input_event_dispose(&input);
        if (is_done)
            break;
    }
    self->manual = NULL;
    return result;
}
