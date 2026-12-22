#include "prompt_answer.h"

#include <string.h>

#include "foundation/utf8.h"

void prompt_answer_init(PromptAnswer *self, const char *default_answer)
{
    runelist_init(&self->text);
    utf8_to_code_points(default_answer, &self->text);
    self->cursor = self->text.length;
    self->fresh = true;
}

void prompt_answer_free(PromptAnswer *self)
{
    runelist_free(&self->text);
}

char *prompt_answer_text(const PromptAnswer *self)
{
    return utf8_from_code_points(self->text.data, self->text.length);
}

void prompt_answer_keep_editing(PromptAnswer *self)
{
    self->fresh = false;
}

void prompt_answer_replace(PromptAnswer *self, const char *text)
{
    runelist_clear(&self->text);
    utf8_to_code_points(text, &self->text);
    self->cursor = self->text.length;
}

void prompt_answer_insert(PromptAnswer *self, const rune *characters, int count)
{
    runelist_insert_range(&self->text, self->cursor, characters, count);
    self->cursor += count;
}

void prompt_answer_type(PromptAnswer *self, const rune *characters, int count)
{
    if (self->fresh)
    {
        runelist_clear(&self->text);
        self->cursor = 0;
    }
    prompt_answer_insert(self, characters, count);
    self->fresh = false;
}

void prompt_answer_edit(PromptAnswer *self, const InputEvent *input)
{
    switch (input->key)
    {
        case KEY_LEFT:
            if (input->modifiers != MODIFIER_NONE)
            {
                return;
            }
            if (self->cursor > 0)
            {
                self->cursor--;
            }
            break;
        case KEY_RIGHT:
            if (input->modifiers != MODIFIER_NONE)
            {
                return;
            }
            if (self->cursor < self->text.length)
            {
                self->cursor++;
            }
            break;
        case KEY_HOME:
            self->cursor = 0;
            break;
        case KEY_END:
            self->cursor = self->text.length;
            break;
        case KEY_BACKSPACE:
            if (self->cursor > 0)
            {
                runelist_remove_range(&self->text, self->cursor - 1, 1);
                self->cursor--;
            }
            break;
        case KEY_DELETE:
            if (self->cursor < self->text.length)
            {
                runelist_remove_range(&self->text, self->cursor, 1);
            }
            break;
        case KEY_CHARACTER:
        {
            char name[48];
            input_event_name(input, name, sizeof(name));
            if (strcmp(name, "C-k") == 0 || strcmp(name, "M-k") == 0)
            {
                runelist_set_length(&self->text, self->cursor);
                break;
            }
            if (input_event_has_ctrl(input) || input_event_has_alt(input))
            {
                return;
            }
            prompt_answer_type(self, &input->character, 1);
            return;
        }
        default:
            return;
    }
    self->fresh = false;
}
