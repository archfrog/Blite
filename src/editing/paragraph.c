#include "paragraph.h"

#include <stdbool.h>
#include <stdlib.h>

#include "characters/display_width.h"
#include "foundation/memory.h"
#include "line_start.h"

/* A word waiting to be put on a line, with the spaces before it. It points into the lines being filled. */
typedef struct WaitingWord
{
    const rune *text; /* borrowed */
    int length;
    int spaces;
} WaitingWord;

/* The lines being filled. */
typedef struct Filling
{
    const Paragraph *paragraph;
    LineList *filled;
    int margin;
    const TabStops *tabs;  /* borrowed */
    RuneList line;
    int width;
    bool has_word;       /* The line has more than its prefix. */
    rune last_character; /* of the word added last */
    int sentence_spaces; /* between sentences that are joined */
    /*
     * The words since the last one that may start a line, with it: a word that may not (a list marker, a rule, "*" + "/"; see
     * line_start_allows_word) goes on a line with the one before it, so the line breaks before them both.
     */
    WaitingWord *waiting; /* owned */
    int waiting_count;
    int waiting_capacity;
    const rune *last_word; /* borrowed: the word queued last, to tell whether it ends a sentence */
    int last_word_length;
} Filling;

void paragraph_init(Paragraph *self)
{
    self->first_line = 0;
    self->last_line = -1;
    intlist_init(&self->text_starts);
    runelist_init(&self->first_prefix);
    runelist_init(&self->rest_prefix);
    self->is_markdown = false;
    self->has_hard_break = false;
}

void paragraph_free(Paragraph *self)
{
    intlist_free(&self->text_starts);
    runelist_free(&self->first_prefix);
    runelist_free(&self->rest_prefix);
}

/* True if text[..end) ends a sentence, also when quotes or parentheses are closed after it. */
static bool ends_sentence(const rune *text, int end)
{
    int i = end - 1;
    while (i > 0 && (text[i] == '"' || text[i] == '\'' || text[i] == ')' || text[i] == '*'))
        i--;
    return i >= 0 && (text[i] == '.' || text[i] == '!' || text[i] == '?');
}

/* Two, if the paragraph has two spaces after a sentence somewhere, as some people write; else one. */
static int find_sentence_spaces(const Paragraph *self, const RuneList *lines)
{
    for (int line = self->first_line; line <= self->last_line; line++)
    {
        const RuneList *text = &lines[line];
        int start = self->text_starts.data[line - self->first_line];
        for (int i = start + 1; i + 2 < text->length; i++)
        {
            if (text->data[i] == ' ' && text->data[i + 1] == ' ' && !line_start_is_blank(text->data[i + 2]) &&
                !line_start_is_blank(text->data[i - 1]) && ends_sentence(text->data + start, i - start))
                return 2;
        }
    }
    return 1;
}

static void start_line(Filling *self, const RuneList *prefix)
{
    runelist_clear(&self->line);
    runelist_add_range(&self->line, prefix->data, prefix->length);
    self->width = display_width_of_line(prefix->data, prefix->length, self->tabs);
    self->has_word = false;
}

/* Puts the waiting words on the line, or on a new one if they don't fit on it together. */
static void place_waiting_words(Filling *self)
{
    if (self->waiting_count == 0)
        return;
    int width = 0;
    for (int i = 0; i < self->waiting_count; i++)
    {
        const WaitingWord *word = &self->waiting[i];
        width += (i > 0 ? word->spaces : 0) + display_width_of_line(word->text, word->length, self->tabs);
    }
    if (self->has_word && self->width + self->waiting[0].spaces + width > self->margin)
    {
        linelist_add_moved(self->filled, &self->line);
        start_line(self, &self->paragraph->rest_prefix);
    }
    for (int i = 0; i < self->waiting_count; i++)
    {
        const WaitingWord *word = &self->waiting[i];
        if (self->has_word)
        {
            runelist_add_repeat(&self->line, ' ', word->spaces);
            self->width += word->spaces;
        }
        runelist_add_range(&self->line, word->text, word->length);
        self->width += display_width_of_line(word->text, word->length, self->tabs);
        self->has_word = true;
    }
    self->waiting_count = 0;
}

static void add_word(Filling *self, const rune *word, int length, int spaces)
{
    /* In Markdown, a "\" at the end of a line is a line break. */
    bool can_start_line = line_start_allows_word(word, length, self->paragraph->is_markdown) &&
                          !(self->paragraph->is_markdown && self->last_character == '\\');
    if (can_start_line)
        place_waiting_words(self);
    if (self->waiting_count == self->waiting_capacity)
    {
        self->waiting_capacity = self->waiting_capacity > 0 ? self->waiting_capacity * 2 : 8;
        self->waiting = mem_realloc(self->waiting, (size_t)self->waiting_capacity * sizeof(WaitingWord));
    }
    WaitingWord *waiting = &self->waiting[self->waiting_count++];
    waiting->text = word;
    waiting->length = length;
    waiting->spaces = spaces;
    self->last_character = word[length - 1];
    self->last_word = word;
    self->last_word_length = length;
}

static void add_words_of_line(Filling *self, const RuneList *text, int start)
{
    bool has_words = self->has_word || self->waiting_count > 0;
    int spaces = has_words ? 1 : 0;
    if (has_words && self->sentence_spaces == 2 && ends_sentence(self->last_word, self->last_word_length))
        spaces = 2;
    int i = line_start_skip_blanks(text->data, start, text->length);
    while (i < text->length)
    {
        int end = i;
        while (end < text->length && !line_start_is_blank(text->data[end]))
            end++;
        add_word(self, text->data + i, end - i, spaces);
        i = line_start_skip_blanks(text->data, end, text->length);
        spaces = i - end;
        for (int blank = end; blank < i; blank++)
        {
            if (text->data[blank] == '\t')
                spaces = 1; /* the text moves, so a tab would no longer line anything up */
        }
    }
}

void paragraph_fill(const Paragraph *self, const RuneList *lines, int margin, const TabStops *tabs, LineList *filled)
{
    Filling filling;
    filling.paragraph = self;
    filling.filled = filled;
    filling.margin = margin;
    filling.tabs = tabs;
    filling.last_character = 0;
    filling.sentence_spaces = find_sentence_spaces(self, lines);
    filling.waiting = NULL;
    filling.waiting_count = 0;
    filling.waiting_capacity = 0;
    filling.last_word = NULL;
    filling.last_word_length = 0;
    runelist_init(&filling.line);
    start_line(&filling, &self->first_prefix);
    for (int line = self->first_line; line <= self->last_line; line++)
        add_words_of_line(&filling, &lines[line], self->text_starts.data[line - self->first_line]);
    place_waiting_words(&filling);
    free(filling.waiting);
    if (self->has_hard_break)
        runelist_add_repeat(&filling.line, ' ', 2);
    linelist_add_moved(filled, &filling.line);
    runelist_free(&filling.line);
}
