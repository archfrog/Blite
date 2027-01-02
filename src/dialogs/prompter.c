#include "prompter.h"

#include <stdlib.h>
#include <string.h>

#include "characters/display_width.h"
#include "characters/unicode.h"
#include "completion_popup.h"
#include "foundation/memory.h"
#include "foundation/utf8.h"
#include "prompt_answer.h"
#include "prompt_history_walk.h"
#include "rendering/color_attributes.h"
#include "rendering/editor_renderer.h"

Prompter *prompter_new(Editor *editor)
{
    Prompter *self = mem_zalloc(sizeof(Prompter));
    self->editor = editor;
    prompt_history_init(&self->history);
    return self;
}

void prompter_free(Prompter *self)
{
    if (self == NULL)
        return;
    prompt_history_free(&self->history);
    free(self);
}

static int width_of(const rune *text, int start, int end)
{
    int width = 0;
    for (int i = start; i < end; i++)
        width += display_width_of(text[i]);
    return width;
}

void prompter_draw_prompt_line(Prompter *self, const char *label, const rune *answer, int length, int cursor)
{
    Screen *screen = self->editor->screen;
    int y = screen_height(screen) - 1;
    int width = screen_width(screen);
    screen_fill(screen, 0, y, width, ' ', COLOR_STATUS);
    int label_width = screen_text(screen, 0, y, label, COLOR_STATUS, width);
    int available = width - label_width - 1;
    if (available < 1)
        available = 1;
    int start = 0;
    int width_before_cursor = width_of(answer, 0, cursor);
    while (start < cursor && width_before_cursor >= available)
    {
        width_before_cursor -= display_width_of(answer[start]); /* Scroll so the cursor stays visible. */
        start++;
    }
    char *visible = utf8_from_code_points(answer + start, length - start);
    screen_text(screen, label_width, y, visible, COLOR_STATUS, available);
    free(visible);
    screen_set_cursor(screen, label_width + width_before_cursor, y);
    screen_set_cursor_visible(screen, 1);
    CursorShape insert = { false, false };
    screen_set_cursor_shape(screen, insert);
}

static void insert_quoted_key(Prompter *self, PromptAnswer *answer)
{
    InputEvent quoted = input_queue_next(&self->editor->input);
    while (quoted.kind == INPUT_REDRAW)
        quoted = input_queue_next(&self->editor->input);
    rune character = quoted.key == KEY_TAB ? '\t' : quoted.character;
    if (input_event_is_key(&quoted) && character != 0)
        prompt_answer_insert(answer, &character, 1);
    prompt_answer_keep_editing(answer);
    input_event_dispose(&quoted);
}

/* What Tab did. */
typedef struct CompletionOutcome
{
    const char *note;     /* to show under the question, "" for nothing */
    bool answers_question; /* A name chosen from the list answers the question, as Enter would. */
} CompletionOutcome;

/*
 * Completes the answer as far as possible, or lets the user choose if that adds nothing: among the names, or, when the answer is
 * the only name already, among all those it is one of, with it selected (so that a folder with one file still has its list).
 */
static CompletionOutcome complete_answer(Prompter *self, const char *label, const Completer *completer, PromptAnswer *answer)
{
    CompletionOutcome outcome;
    outcome.answers_question = false;
    char *typed = prompt_answer_text(answer);
    CompletionList list;
    completion_list_init(&list);
    completion_list_fill(&list, completer, typed);
    outcome.note = list.names.length == 0 ? "No matches." : "";
    char *completed = completion_list_common_answer(&list, typed);
    if (list.names.length > 0 && strcmp(completed, typed) == 0)
    {
        free(completed);
        CompletionChoice choice;
        if (list.names.length > 1)
        {
            choice = completion_popup_choose(self->editor, label, typed, completer, NULL);
        }
        else
        {
            char *before_name = mem_strndup(typed, list.start);
            choice = completion_popup_choose(self->editor, label, before_name, completer, list.names.data[0]);
            free(before_name);
        }
        completed = choice.answer;
        outcome.answers_question = choice.answers_question;
    }
    if (completed != NULL)
        prompt_answer_replace(answer, completed);
    prompt_answer_keep_editing(answer);
    free(completed);
    completion_list_free(&list);
    free(typed);
    return outcome;
}

char *prompter_ask(Prompter *self, const char *label, const char *default_answer, const char *history_kind,
                   const Completer *completer)
{
    Editor *editor = self->editor;
    Screen *screen = editor->screen;
    PromptAnswer answer;
    prompt_answer_init(&answer, default_answer);
    PromptHistoryWalk walk;
    prompt_history_walk_init(&walk, prompt_history_for(&self->history, history_kind));
    const char *note = "";
    char *result = NULL;
    for (;;)
    {
        editor_renderer_draw_all(editor->renderer);
        if (note[0] != '\0')
        {
            StringBuilder text;
            sb_init(&text);
            sb_append_char(&text, ' ');
            sb_append(&text, note);
            sb_append_char(&text, ' ');
            screen_text(screen, 0, screen_height(screen) - 2, sb_text(&text), COLOR_POPUP, screen_width(screen));
            sb_free(&text);
        }
        prompter_draw_prompt_line(self, label, answer.text.data, answer.text.length, answer.cursor);
        screen_flush(screen, editor->terminal);
        InputEvent input = input_queue_next(&editor->input);
        note = "";
        if (input.kind == INPUT_REDRAW)
            continue;
        if (input.kind == INPUT_PASTE)
        {
            const char *text = input.pasted_text;
            const char *newline = strchr(text, '\n');
            char *first = newline != NULL ? mem_strndup(text, (size_t)(newline - text)) : mem_strdup(text);
            int count;
            rune *characters = utf8_code_points(first, &count);
            prompt_answer_type(&answer, characters, count);
            free(characters);
            free(first);
            input_event_dispose(&input);
            continue;
        }
        bool handled = true;
        switch (input.key)
        {
            case KEY_ESCAPE:
                goto done;
            case KEY_ENTER:
                result = prompt_answer_text(&answer);
                prompt_history_add(&self->history, history_kind, result);
                goto done;
            case KEY_UP:
            case KEY_DOWN:
            {
                const char *text;
                if (input.key == KEY_UP)
                {
                    char *shown = prompt_answer_text(&answer);
                    text = prompt_history_walk_older(&walk, shown);
                    free(shown);
                }
                else
                {
                    text = prompt_history_walk_newer(&walk);
                }
                if (text != NULL)
                    prompt_answer_replace(&answer, text);
                prompt_answer_keep_editing(&answer);
                break;
            }
            case KEY_TAB:
                if (completer != NULL)
                {
                    CompletionOutcome outcome = complete_answer(self, label, completer, &answer);
                    note = outcome.note;
                    if (outcome.answers_question)
                    {
                        result = prompt_answer_text(&answer);
                        prompt_history_add(&self->history, history_kind, result);
                        goto done;
                    }
                }
                break;
            case KEY_INSERT:
                editor_refresh_scrap(editor);
                if (editor->scrap != NULL)
                {
                    const rune *line;
                    int length;
                    scrap_first_line(editor->scrap, &line, &length);
                    prompt_answer_insert(&answer, line, length);
                }
                prompt_answer_keep_editing(&answer);
                break;
            default:
                handled = false;
                break;
        }
        if (handled)
            continue;
        char name[48];
        input_event_name(&input, name, sizeof(name));
        if (strcmp(name, "M-q") == 0)
        {
            insert_quoted_key(self, &answer);
            continue;
        }
        prompt_answer_edit(&answer, &input);
    }
done:
    prompt_history_walk_free(&walk);
    prompt_answer_free(&answer);
    return result;
}

rune prompter_ask_letter(Prompter *self, const char *question, const char *allowed)
{
    Editor *editor = self->editor;
    for (;;)
    {
        editor_renderer_prepare_frame(editor->renderer);
        prompter_draw_prompt_line(self, question, NULL, 0, 0);
        screen_flush(editor->screen, editor->terminal);
        InputEvent input = input_queue_next(&editor->input);
        if (!input_event_is_key(&input))
        {
            input_event_dispose(&input);
            continue;
        }
        if (input.key == KEY_ESCAPE)
            return 0;
        if (input.key == KEY_ENTER && strchr(allowed, 'n') != NULL)
            return 'n';
        if (input_event_is_plain_character(&input) && input.character < 0x10000)
        {
            rune letter = unicode_to_lower(input.character);
            if (letter < 0x80 && letter != 0 && strchr(allowed, letter) != NULL)
                return letter;
        }
    }
}

bool prompter_ask_direction(Prompter *self, const char *question, Direction *direction)
{
    Editor *editor = self->editor;
    for (;;)
    {
        editor_renderer_prepare_frame(editor->renderer);
        prompter_draw_prompt_line(self, question, NULL, 0, 0);
        screen_set_cursor_visible(editor->screen, 0);
        screen_flush(editor->screen, editor->terminal);
        InputEvent input = input_queue_next(&editor->input);
        if (!input_event_is_key(&input))
        {
            input_event_dispose(&input);
            continue;
        }
        switch (input.key)
        {
            case KEY_UP:
                *direction = DIRECTION_UP;
                return true;
            case KEY_DOWN:
                *direction = DIRECTION_DOWN;
                return true;
            case KEY_LEFT:
                *direction = DIRECTION_LEFT;
                return true;
            case KEY_RIGHT:
                *direction = DIRECTION_RIGHT;
                return true;
            default:
                return false;
        }
    }
}
