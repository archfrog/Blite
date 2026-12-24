/*
 * Checks paste_batch_text, which tells pasted text from typed keys on Windows, where the console delivers a paste as key presses
 * and the tests in tests/ can't run (they need a Unix pty). CI runs it on its Windows runners ("make windows-tests"); it also runs
 * under Wine, and anywhere else, as it uses no Windows API. Exits with 0 if every check passed.
 */
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "terminals/input_event.h"
#include "terminals/paste_batch.h"

#define MAX_KEYS 32

static int failures = 0;

/* A key press, built here so that the test needs nothing but paste_batch.c and what it uses. */
static InputEvent key_event(KeyCode key, rune character, int modifiers)
{
    InputEvent event;
    memset(&event, 0, sizeof(event));
    event.kind = INPUT_KEY;
    event.key = key;
    event.character = character;
    event.modifiers = modifiers;
    return event;
}

/*
 * The keys a short description stands for: a character for itself, '\n' Enter, '\t' Tab, '^' Shift with the next character and
 * '~' a key that is neither (Up).
 */
static int keys_of(const char *description, InputEvent *keys)
{
    int count = 0;
    for (const char *c = description; *c != '\0' && count < MAX_KEYS; c++)
    {
        if (*c == '\n')
        {
            keys[count++] = key_event(KEY_ENTER, 0, MODIFIER_NONE);
        }
        else if (*c == '\t')
        {
            keys[count++] = key_event(KEY_TAB, 0, MODIFIER_NONE);
        }
        else if (*c == '~')
        {
            keys[count++] = key_event(KEY_UP, 0, MODIFIER_NONE);
        }
        else if (*c == '^' && c[1] != '\0')
        {
            c++;
            keys[count++] = key_event(KEY_CHARACTER, (unsigned char)*c, MODIFIER_SHIFT);
        }
        else
        {
            keys[count++] = key_event(KEY_CHARACTER, (unsigned char)*c, MODIFIER_NONE);
        }
    }
    return count;
}

/* Checks that `description`'s keys are pasted as `expected`, or are typed keys if `expected` is NULL. */
static void check(const char *what, const char *description, const char *expected)
{
    InputEvent keys[MAX_KEYS];
    int count = keys_of(description, keys);
    char *text = paste_batch_text(keys, count);
    bool ok = expected == NULL ? text == NULL : text != NULL && strcmp(text, expected) == 0;
    printf("%s  %s\n", ok ? "ok  " : "FAIL", what);
    if (!ok)
    {
        failures++;
    }
    free(text);
}

int main(void)
{
    check("plain text is a paste", "int x;", "int x;");
    check("indented code is a paste", "\tif (x)\n\t\ty++;\n", "\tif (x)\n\t\ty++;\n");
    check("a part that starts with Enter is a paste", "\n    y++;", "\n    y++;");
    check("a part that starts with Tab is a paste", "\t}\n", "\t}\n");
    check("one or two keys are typed", "ab", NULL);
    check("Enter held down is typed", "\n\n\n\n", NULL);
    check("Tab held down is typed", "\t\t\t", NULL);
    check("a key with Shift is typed", "ab^c", NULL);
    check("another key is typed", "ab~c", NULL);
    check("no keys are typed", "", NULL);
    if (paste_batch_text(NULL, 3) != NULL)
    {
        printf("FAIL  no array\n");
        failures++;
    }
    else
    {
        printf("ok    no array\n");
    }
    printf("%s\n", failures == 0 ? "All checks passed." : "Some checks FAILED.");
    return failures == 0 ? 0 : 1;
}
