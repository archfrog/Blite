#include "completion_popup.h"

#include <stdlib.h>
#include <string.h>

#include "characters/display_width.h"
#include "core/file_names.h"
#include "foundation/memory.h"
#include "foundation/string_builder.h"
#include "platform/file_system.h"
#include "popup_list.h"

#define MAX_ANSWER_WIDTH 50

typedef struct CompletionPopup
{
    const Completer *completer;
    CompletionList list;
    StringBuilder typed;   /* the answer, with what is typed while the list is shown */
    size_t minimum_length; /* without folders, Backspace stops at the start of the name */
    PopupList *popup;
    const char *label;
    char *chosen;          /* NULL until Enter is pressed */
    int chose_complete;    /* the chosen name was a complete one: not a folder, and nothing more can follow it */
} CompletionPopup;

/* The folder above another one, as an answer to show the list of, and the name to select there. */
typedef struct ParentFolder
{
    char *folder; /* malloc'd; "" for the current folder */
    char *child;  /* the folder that was left, as it is listed there ("deep/"); malloc'd, NULL if it isn't listed there */
} ParentFolder;

/* A name that something can follow: a folder (it ends with a separator) or a command that takes more (a space). */
static int is_open_name(const char *name)
{
    size_t length = strlen(name);
    return length > 0 && (fs_is_separator(name[length - 1]) || name[length - 1] == ' ');
}

static int is_folder_name(const char *name)
{
    size_t length = strlen(name);
    return length > 0 && fs_is_separator(name[length - 1]);
}

/* True for a folder that has none above it: "/", "\\", "C:\\". */
static int is_root(const char *folder, size_t length)
{
    size_t i = length >= 2 && folder[1] == ':' ? 2 : 0;
    if (i == length)
    {
        return 0;
    }
    for (; i < length; i++)
    {
        if (!fs_is_separator(folder[i]))
        {
            return 0;
        }
    }
    return 1;
}

/* The first `length` bytes of `folder`, then "..", then a separator; malloc'd. */
static char *folder_with_dot_dot(const char *folder, size_t length)
{
    StringBuilder parent;
    sb_init(&parent);
    sb_append_n(&parent, folder, length);
    sb_append(&parent, "..");
    sb_append_char(&parent, fs_separator());
    return sb_take(&parent);
}

/*
 * The folder above `folder` (as typed: "" for the current one, else ending with a separator), as Midnight Commander's "..":
 * "source/deep/" gives "source/" with "deep/" to select, "" the full path of the folder above the current one, "~/" the folder
 * above the home folder. Returns 0, with nothing to free, for a root folder, which has none above it.
 */
static int parent_of(const char *folder, ParentFolder *parent)
{
    parent->folder = NULL;
    parent->child = NULL;
    size_t length = strlen(folder);
    if (length == 0)
    {
        /* Above the current folder: its full path, so that the title says where the list is and the folder left is known. */
        char *current = fs_current_directory();
        if (current == NULL)
        {
            parent->folder = folder_with_dot_dot("", 0);
            return 1;
        }
        StringBuilder full;
        sb_init(&full);
        sb_append(&full, current);
        if (full.length == 0 || !fs_is_separator(full.data[full.length - 1]))
        {
            sb_append_char(&full, fs_separator());
        }
        free(current);
        int found = parent_of(sb_text(&full), parent);
        sb_free(&full);
        return found;
    }
    if (is_root(folder, length))
    {
        return 0;
    }
    if (folder[0] == '~' && (length == 1 || fs_is_separator(folder[1])))
    {
        char *expanded = file_names_expand_home(folder);
        int found = expanded[0] != '~' && parent_of(expanded, parent);
        free(expanded);
        return found;
    }
    size_t end = length - 1; /* the separator after the last name */
    size_t begin = end;
    while (begin > 0 && !fs_is_separator(folder[begin - 1]))
    {
        begin--;
    }
    size_t name_length = end - begin;
    if (name_length == 2 && strncmp(folder + begin, "..", 2) == 0)
    {
        parent->folder = folder_with_dot_dot(folder, length);
    }
    else if (name_length == 1 && folder[begin] == '.')
    {
        parent->folder = folder_with_dot_dot(folder, begin);
    }
    else
    {
        parent->folder = mem_strndup(folder, begin);
        parent->child = mem_strndup(folder + begin, length - begin);
    }
    return 1;
}

static void parent_folder_free(ParentFolder *parent)
{
    free(parent->folder);
    free(parent->child);
}

/* The folder part of the answer, which the names are in; malloc'd. */
static char *current_folder(const CompletionPopup *self)
{
    return mem_strndup(sb_text(&self->typed), self->list.start);
}

/* The list starts with "../" while it shows a whole folder (no letters typed after it) that has one above it. */
static int shows_parent(const CompletionPopup *self)
{
    if (!self->completer->lists_folders || self->typed.length != self->list.start)
    {
        return 0;
    }
    char *folder = current_folder(self);
    ParentFolder parent;
    int found = parent_of(folder, &parent);
    if (found)
    {
        parent_folder_free(&parent);
    }
    free(folder);
    return found;
}

/* The question and the answer so far, as they would be on the prompt line; malloc'd. */
static char *title_of(const CompletionPopup *self)
{
    char *answer = file_names_shorten(sb_text(&self->typed), MAX_ANSWER_WIDTH);
    StringBuilder title;
    sb_init(&title);
    sb_append(&title, self->label);
    sb_append(&title, answer);
    free(answer);
    return sb_take(&title);
}

/* Stands for the names of an open folder that has nothing to list; the hint line says what Enter and Backspace do there. */
#define EMPTY_FOLDER_ITEM "(empty)"

static void add_items(void *context, StringList *items)
{
    CompletionPopup *self = context;
    const CompletionList *list = &self->list;
    if (shows_parent(self))
    {
        char up[] = { '.', '.', fs_separator(), '\0' };
        strlist_add(items, up);
    }
    if (list->names.length == 0)
    {
        strlist_add(items, EMPTY_FOLDER_ITEM);
        return;
    }
    int has_notes = 0;
    int widest = 0;
    for (int i = 0; i < list->names.length; i++)
    {
        int width = display_width_of_text(list->names.data[i]);
        widest = width > widest ? width : widest;
        has_notes = has_notes || list->notes.data[i][0] != '\0';
    }
    for (int i = 0; i < list->names.length; i++)
    {
        StringBuilder item;
        sb_init(&item);
        sb_append(&item, list->names.data[i]);
        if (has_notes)
        {
            sb_append_repeat(&item, ' ', widest - display_width_of_text(list->names.data[i]) + 2);
            sb_append(&item, list->notes.data[i]);
        }
        strlist_add_owned(items, sb_take(&item));
    }
}

/* Takes a longer or shorter answer, unless nothing matches it. */
static int try_answer(CompletionPopup *self, const char *answer)
{
    CompletionList list;
    completion_list_init(&list);
    completion_list_fill(&list, self->completer, answer);
    if (list.names.length == 0)
    {
        completion_list_free(&list);
        return 0;
    }
    completion_list_free(&self->list);
    self->list = list;
    sb_clear(&self->typed);
    sb_append(&self->typed, answer);
    return 1;
}

/* Shows what is in a folder chosen from the list, also when it has nothing to list. */
static void open_folder(CompletionPopup *self, const char *answer)
{
    completion_list_free(&self->list);
    completion_list_init(&self->list);
    completion_list_fill(&self->list, self->completer, answer);
    sb_clear(&self->typed);
    sb_append(&self->typed, answer);
}

/* Goes to the folder above; returns the item to select there (the folder that was left), or -1 if there is none above. */
static int go_up(CompletionPopup *self)
{
    char *folder = current_folder(self);
    ParentFolder parent;
    int found = parent_of(folder, &parent);
    free(folder);
    if (!found)
    {
        return -1;
    }
    open_folder(self, parent.folder);
    int selection = 0;
    for (int i = 0; parent.child != NULL && i < self->list.names.length; i++)
    {
        if (strcmp(self->list.names.data[i], parent.child) == 0)
        {
            selection = i + (shows_parent(self) ? 1 : 0);
        }
    }
    parent_folder_free(&parent);
    return selection;
}

static int type_character(CompletionPopup *self, int character)
{
    StringBuilder answer;
    sb_init(&answer);
    sb_append(&answer, sb_text(&self->typed));
    sb_append_code_point(&answer, character);
    int is_taken = try_answer(self, sb_text(&answer));
    sb_free(&answer);
    return is_taken;
}

/* Deletes the last letter typed after the folder (or, without folders, after where the list began); returns 0 if there is none. */
static int delete_character(CompletionPopup *self)
{
    size_t length = self->typed.length;
    size_t limit = self->completer->lists_folders ? self->list.start : self->minimum_length;
    if (length <= limit)
    {
        return 0;
    }
    do
    {
        length--;
    }
    while (length > limit && (self->typed.data[length] & 0xC0) == 0x80);
    char *answer = mem_strndup(sb_text(&self->typed), length);
    int is_taken = try_answer(self, answer);
    free(answer);
    return is_taken;
}

static void update_title(CompletionPopup *self)
{
    char *title = title_of(self);
    popup_list_set_title(self->popup, title);
    free(title);
}

/* The key as the list takes it: in the navigator, Left goes up as Backspace does and Right opens or chooses as Enter does. */
static KeyCode key_of(const CompletionPopup *self, const InputEvent *input)
{
    if (self->completer->lists_folders && input->key == KEY_LEFT)
    {
        return KEY_BACKSPACE;
    }
    if (self->completer->lists_folders && input->key == KEY_RIGHT)
    {
        return KEY_ENTER;
    }
    return input->key;
}

static PopupResponse handle_key(void *context, const InputEvent *input, int selection)
{
    CompletionPopup *self = context;
    KeyCode key = key_of(self, input);
    if (key == KEY_ENTER)
    {
        int first_name = shows_parent(self) ? 1 : 0;
        if (selection < first_name)
        {
            int up = go_up(self);
            update_title(self);
            return popup_response_other_items(up < 0 ? 0 : up);
        }
        if (self->list.names.length == 0)
        {
            self->chosen = mem_strdup(sb_text(&self->typed)); /* an empty folder: the folder is the answer */
            self->chose_complete = 0;
            return popup_response(1, 0);
        }
        const char *name = self->list.names.data[selection - first_name];
        char *answer = completion_list_answer_with(&self->list, sb_text(&self->typed), selection - first_name);
        if (is_folder_name(name))
        {
            open_folder(self, answer);
            free(answer);
            update_title(self);
            /* The first name in it is selected, not "..": in an empty folder, Enter then takes the folder. */
            return popup_response_other_items(shows_parent(self) ? 1 : 0);
        }
        self->chosen = answer; /* a file or a command */
        self->chose_complete = !is_open_name(name);
        return popup_response(1, selection);
    }
    if (key == KEY_TAB)
    {
        int is_back = input_event_has_shift(input);
        return popup_response(0, is_back ? selection - 1 : selection + 1);
    }
    int is_changed = 0;
    if (key == KEY_BACKSPACE)
    {
        is_changed = delete_character(self);
        if (!is_changed && self->completer->lists_folders)
        {
            int up = go_up(self); /* no letters to delete: to the folder above, as ".." */
            if (up >= 0)
            {
                update_title(self);
                return popup_response_other_items(up);
            }
        }
    }
    else if (input_event_is_plain_character(input))
    {
        is_changed = type_character(self, input->character);
    }
    if (!is_changed)
    {
        return popup_response(0, selection);
    }
    update_title(self);
    return popup_response_other_items(0);
}

CompletionChoice completion_popup_choose(Editor *editor, const char *label, const char *answer, const Completer *completer)
{
    CompletionPopup self;
    self.completer = completer;
    self.popup = editor->popup;
    self.label = label;
    self.chosen = NULL;
    self.chose_complete = 0;
    self.minimum_length = 0;
    completion_list_init(&self.list);
    sb_init(&self.typed);
    if (try_answer(&self, answer))
    {
        self.minimum_length = self.list.start;
        char *title = title_of(&self);
        const char *hint = completer->lists_folders
                               ? "\xE2\x86\x91\xE2\x86\x93 select  \xE2\x86\x92/Enter open or choose  "
                                 "\xE2\x86\x90/Backspace up  letters filter  Esc back"
                               : "\xE2\x86\x91\xE2\x86\x93 select  Enter choose  letters: only names starting with them  Esc back";
        popup_list_show(editor->popup, title, add_items, shows_parent(&self) ? 1 : 0, hint, handle_key, &self, NULL);
        free(title);
    }
    completion_list_free(&self.list);
    sb_free(&self.typed);
    CompletionChoice choice;
    choice.answer = self.chosen;
    choice.answers_question = self.chosen != NULL && self.chose_complete && completer->chooses_answer;
    return choice;
}
