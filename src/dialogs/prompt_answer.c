#include "prompt_answer.h"

#include <string.h>

#include "foundation/utf8.h"

void prompt_answer_init(PromptAnswer *answer, const char *default_answer)
{
    intlist_init(&answer->text);
    utf8_to_code_points(default_answer, &answer->text);
    answer->cursor = answer->text.length;
    answer->fresh = 1;
}

void prompt_answer_free(PromptAnswer *answer)
{
    intlist_free(&answer->text);
}

char *prompt_answer_text(const PromptAnswer *answer)
{
    return utf8_from_code_points(answer->text.data, answer->text.length);
}

void prompt_answer_keep_editing(PromptAnswer *answer)
{
    answer->fresh = 0;
}

void prompt_answer_replace(PromptAnswer *answer, const char *text)
{
    intlist_clear(&answer->text);
    utf8_to_code_points(text, &answer->text);
    answer->cursor = answer->text.length;
}

void prompt_answer_insert(PromptAnswer *answer, const int *characters, int count)
{
    intlist_insert_range(&answer->text, answer->cursor, characters, count);
    answer->cursor += count;
}

void prompt_answer_type(PromptAnswer *answer, const int *characters, int count)
{
    if (answer->fresh)
    {
        intlist_clear(&answer->text);
        answer->cursor = 0;
    }
    prompt_answer_insert(answer, characters, count);
    answer->fresh = 0;
}

void prompt_answer_edit(PromptAnswer *answer, const InputEvent *input)
{
    switch (input->key)
    {
        case KEY_LEFT:
            if (input->modifiers != MODIFIER_NONE)
            {
                return;
            }
            if (answer->cursor > 0)
            {
                answer->cursor--;
            }
            break;
        case KEY_RIGHT:
            if (input->modifiers != MODIFIER_NONE)
            {
                return;
            }
            if (answer->cursor < answer->text.length)
            {
                answer->cursor++;
            }
            break;
        case KEY_HOME:
            answer->cursor = 0;
            break;
        case KEY_END:
            answer->cursor = answer->text.length;
            break;
        case KEY_BACKSPACE:
            if (answer->cursor > 0)
            {
                intlist_remove_range(&answer->text, answer->cursor - 1, 1);
                answer->cursor--;
            }
            break;
        case KEY_DELETE:
            if (answer->cursor < answer->text.length)
            {
                intlist_remove_range(&answer->text, answer->cursor, 1);
            }
            break;
        case KEY_CHARACTER:
        {
            char name[48];
            input_event_name(input, name, sizeof(name));
            if (strcmp(name, "C-k") == 0 || strcmp(name, "M-k") == 0)
            {
                intlist_set_length(&answer->text, answer->cursor);
                break;
            }
            if (input_event_has_ctrl(input) || input_event_has_alt(input))
            {
                return;
            }
            prompt_answer_type(answer, &input->character, 1);
            return;
        }
        default:
            return;
    }
    answer->fresh = 0;
}
