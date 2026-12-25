#include "help_browser.h"

#include <stdlib.h>
#include <string.h>

#include "characters/display_width.h"
#include "characters/unicode.h"
#include "foundation/memory.h"
#include "foundation/string_builder.h"
#include "foundation/utf8.h"
#include "help/manual.h"
#include "help_viewer.h"
#include "popup_list.h"
#include "rendering/color_attributes.h"
#include "rendering/editor_renderer.h"
#include "terminals/key_names.h"

/* In the help menu, the entry for key-specific help instead of a page. */
#define KEY_SPECIFIC_HELP (-1)
/* It comes after this many pages, as in BRIEF: after "Help on help" and "Quick reference". */
#define KEY_SPECIFIC_POSITION 2

struct HelpBrowser
{
    Editor *editor;
    Manual *manual; /* owned; read at the first Alt+H */
    HelpViewer *viewer;
};

/* What a menu shows, and what was chosen in it. */
typedef struct HelpMenu
{
    StringList labels;
    const char *title; /* while it is shown */
    int chosen;        /* the index of the entry chosen with Enter, or -1 */
} HelpMenu;

HelpBrowser *help_browser_new(Editor *editor)
{
    HelpBrowser *self = mem_zalloc(sizeof(HelpBrowser));
    self->editor = editor;
    self->viewer = help_viewer_new(editor);
    return self;
}

void help_browser_free(HelpBrowser *self)
{
    if (self == NULL)
        return;
    manual_free(self->manual);
    help_viewer_free(self->viewer);
    free(self);
}

/* The entries, centered as in BRIEF's menus: in the width of the widest one, or of the title if it is wider. */
static void menu_items(void *context, StringList *items)
{
    const HelpMenu *menu = context;
    int width = display_width_of_text(menu->title) + 2; /* popup_list makes a list this much wider than its title */
    for (int i = 0; i < menu->labels.length; i++)
    {
        int label_width = display_width_of_text(menu->labels.data[i]);
        width = label_width > width ? label_width : width;
    }
    StringBuilder item;
    sb_init(&item);
    for (int i = 0; i < menu->labels.length; i++)
    {
        int room = width - display_width_of_text(menu->labels.data[i]);
        sb_clear(&item);
        sb_append_repeat(&item, ' ', room / 2);
        sb_append(&item, menu->labels.data[i]);
        sb_append_repeat(&item, ' ', room - room / 2);
        strlist_add(items, sb_text(&item));
    }
    sb_free(&item);
}

/* The next entry after `selection` whose label starts with `letter` (case ignored), or `selection` if none does. */
static int entry_starting_with(const HelpMenu *menu, rune letter, int selection)
{
    rune wanted = unicode_to_lower(letter);
    for (int step = 1; step <= menu->labels.length; step++)
    {
        int index = (selection + step) % menu->labels.length;
        const char *label = menu->labels.data[index];
        rune first;
        utf8_decode(label, strlen(label), &first, NULL);
        if (unicode_to_lower(first) == wanted)
            return index;
    }
    return selection;
}

static PopupResponse menu_key(void *context, const InputEvent *input, int selection)
{
    HelpMenu *menu = context;
    if (input->key == KEY_ENTER && input->modifiers == MODIFIER_NONE)
    {
        menu->chosen = selection;
        return popup_response(true, selection);
    }
    if (input->key == KEY_KEYPAD_MINUS)
        return popup_response(true, selection);
    if (input->key == KEY_CHARACTER && input->modifiers == MODIFIER_NONE)
        return popup_response(false, entry_starting_with(menu, input->character, selection));
    return popup_response(false, selection);
}

/* Shows a menu; returns the index of the entry chosen, or -1 if the user went back (Esc, Keypad minus). */
static int run_menu(HelpBrowser *self, const char *title, HelpMenu *menu, int selection, const char *hint)
{
    menu->chosen = -1;
    menu->title = title;
    popup_list_show(self->editor->popup, title, menu_items, selection, hint, menu_key, menu, NULL);
    return menu->chosen;
}

/*
 * Shows a page of the manual: its sections in a menu, each shown in the viewer, or the page itself if it has none. Returns
 * HELP_VIEWER_CLOSE if the help must be left.
 */
static HelpViewerExit open_page(HelpBrowser *self, int page)
{
    IntList sections;
    intlist_init(&sections);
    manual_sections(self->manual, page, &sections);
    if (sections.length == 0)
    {
        HelpViewerExit shown = help_viewer_show(self->viewer, self->manual, manual_whole_page(self->manual, page));
        intlist_free(&sections);
        return shown;
    }
    HelpViewerExit result = HELP_VIEWER_BACK;
    HelpMenu menu;
    strlist_init(&menu.labels);
    for (int i = 0; i < sections.length; i++)
    {
        char *title = manual_topic_title(self->manual, manual_section(self->manual, page, sections.data[i]));
        strlist_add_owned(&menu.labels, title);
    }
    char *page_title = manual_topic_title(self->manual, manual_whole_page(self->manual, page));
    int selection = 0;
    for (;;)
    {
        int chosen = run_menu(self, page_title, &menu, selection,
                              "\xE2\x86\x91\xE2\x86\x93=choose  Enter=show  Esc=back to the help menu");
        if (chosen < 0)
            break;
        selection = chosen;
        /* Esc and Keypad minus alike come back to this menu */
        result = help_viewer_show(self->viewer, self->manual, manual_section(self->manual, page, sections.data[chosen]));
        if (result == HELP_VIEWER_CLOSE)
            break;
    }
    free(page_title);
    strlist_free(&menu.labels);
    intlist_free(&sections);
    return result;
}

/* Shows `message` on the status line over the editor, without a popup. */
static void show_status(HelpBrowser *self, const char *message)
{
    Editor *editor = self->editor;
    Screen *screen = editor->screen;
    editor_renderer_draw_all(editor->renderer);
    int screen_w = screen_width(screen);
    int screen_h = screen_height(screen);
    screen_fill(screen, 0, screen_h - 1, screen_w, ' ', COLOR_STATUS);
    screen_text(screen, 1, screen_h - 1, message, COLOR_STATUS, screen_w - 2);
    screen_set_cursor_visible(screen, 0);
    screen_flush(screen, editor->terminal);
}

/*
 * Key-specific help: asks for keys and shows what describes them, until Esc at the question. Esc on a page asks again, as in
 * BRIEF; Keypad minus there goes back to the Help Menu.
 */
static HelpViewerExit key_specific_help(HelpBrowser *self)
{
    HelpViewerExit result = HELP_VIEWER_BACK;
    const char *question = "Press the key you want help on, Esc to go back.";
    char *message = mem_strdup(question);
    for (;;)
    {
        show_status(self, message);
        InputEvent input = input_queue_next(&self->editor->input);
        if (!input_event_is_key(&input))
        {
            input_event_dispose(&input);
            continue;
        }
        char name[48];
        input_event_name(&input, name, sizeof(name));
        input_event_dispose(&input);
        if (strcmp(name, "Esc") == 0)
            break;
        HelpTopic topic;
        if (manual_find_key(self->manual, name, &topic))
        {
            result = help_viewer_show(self->viewer, self->manual, topic);
            if (result != HELP_VIEWER_BACK)
                break;
            free(message);
            message = mem_strdup(question);
            continue;
        }
        char *display = key_names_display_name(name);
        StringBuilder text;
        sb_init(&text);
        sb_append_format(&text, "The help doesn't describe %s. Press another key, or Esc to go back.", display);
        free(display);
        free(message);
        message = sb_take(&text);
    }
    free(message);
    return result;
}

void help_browser_show(HelpBrowser *self)
{
    if (self->manual == NULL)
        self->manual = manual_new();
    HelpMenu menu;
    strlist_init(&menu.labels);
    IntList pages;
    intlist_init(&pages);
    for (int i = 0; i < manual_menu_count(self->manual); i++)
    {
        if (i == KEY_SPECIFIC_POSITION)
        {
            strlist_add(&menu.labels, "Key-specific help");
            intlist_add(&pages, KEY_SPECIFIC_HELP);
        }
        strlist_add(&menu.labels, manual_menu_entry(self->manual, i)->label);
        intlist_add(&pages, manual_menu_entry(self->manual, i)->page);
    }
    if (pages.length <= KEY_SPECIFIC_POSITION)
    {
        strlist_add(&menu.labels, "Key-specific help");
        intlist_add(&pages, KEY_SPECIFIC_HELP);
    }
    int selection = 0;
    for (;;)
    {
        int chosen = run_menu(self, "Help Menu", &menu, selection, "\xE2\x86\x91\xE2\x86\x93=choose  Enter=open  Esc=close");
        if (chosen < 0)
            break;
        selection = chosen;
        int page = pages.data[chosen];
        HelpViewerExit result = page == KEY_SPECIFIC_HELP ? key_specific_help(self) : open_page(self, page);
        if (result == HELP_VIEWER_CLOSE)
            break;
    }
    intlist_free(&pages);
    strlist_free(&menu.labels);
}
