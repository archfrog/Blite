#include "completion_popup.h"

#include <stdlib.h>
#include <string.h>

#include "characters/display_width.h"
#include "core/file_names.h"
#include "foundation/memory.h"
#include "foundation/string_builder.h"
#include "popup_list.h"

#define MAX_ANSWER_WIDTH 50

typedef struct CompletionPopup
{
    const Completer *completer;
    CompletionList list;
    StringBuilder typed;   /* the answer, with what is typed while the list is shown */
    size_t minimum_length; /* Backspace stops at the start of the name */
    PopupList *popup;
    const char *label;
    char *chosen;          /* NULL until Enter is pressed */
} CompletionPopup;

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

static void add_items(void *context, StringList *items)
{
    CompletionPopup *self = context;
    const CompletionList *list = &self->list;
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

static int delete_character(CompletionPopup *self)
{
    size_t length = self->typed.length;
    if (length <= self->minimum_length)
    {
        return 0;
    }
    do
    {
        length--;
    }
    while (length > self->minimum_length && (self->typed.data[length] & 0xC0) == 0x80);
    char *answer = mem_strndup(sb_text(&self->typed), length);
    int is_taken = try_answer(self, answer);
    free(answer);
    return is_taken;
}

static PopupResponse handle_key(void *context, const InputEvent *input, int selection)
{
    CompletionPopup *self = context;
    if (input->key == KEY_ENTER)
    {
        self->chosen = completion_list_answer_with(&self->list, sb_text(&self->typed), selection);
        return popup_response(1, selection);
    }
    if (input->key == KEY_TAB)
    {
        int is_back = input_event_has_shift(input);
        return popup_response(0, is_back ? selection - 1 : selection + 1);
    }
    int is_changed = 0;
    if (input->key == KEY_BACKSPACE)
    {
        is_changed = delete_character(self);
    }
    else if (input_event_is_plain_character(input))
    {
        is_changed = type_character(self, input->character);
    }
    if (!is_changed)
    {
        return popup_response(0, selection);
    }
    char *title = title_of(self);
    popup_list_set_title(self->popup, title);
    free(title);
    return popup_response(0, 0);
}

char *completion_popup_choose(Editor *editor, const char *label, const char *answer, const Completer *completer)
{
    CompletionPopup self;
    self.completer = completer;
    self.popup = editor->popup;
    self.label = label;
    self.chosen = NULL;
    self.minimum_length = 0;
    completion_list_init(&self.list);
    sb_init(&self.typed);
    if (try_answer(&self, answer))
    {
        self.minimum_length = self.list.start;
        char *title = title_of(&self);
        popup_list_show(editor->popup, title, add_items, 0,
                        "\xE2\x86\x91\xE2\x86\x93 select  Enter choose  letters: only names starting with them  Esc back",
                        handle_key, &self, NULL);
        free(title);
    }
    completion_list_free(&self.list);
    sb_free(&self.typed);
    return self.chosen;
}
