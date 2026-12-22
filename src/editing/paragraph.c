#include "paragraph.h"

#include <stdbool.h>

#include "characters/display_width.h"
#include "line_start.h"

/* The lines being filled. */
typedef struct Filling
{
    const Paragraph *paragraph;
    LineList *filled;
    int margin;
    int tab_width;
    RuneList line;
    int width;
    bool has_word;       /* The line has more than its prefix. */
    rune last_character; /* of the word added last */
    int sentence_spaces; /* between sentences that are joined */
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
    {
        i--;
    }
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
            {
                return 2;
            }
        }
    }
    return 1;
}

static void start_line(Filling *self, const RuneList *prefix)
{
    runelist_clear(&self->line);
    runelist_add_range(&self->line, prefix->data, prefix->length);
    self->width = display_width_of_line(prefix->data, prefix->length, self->tab_width);
    self->has_word = false;
}

static void add_word(Filling *self, const rune *word, int length, int spaces)
{
    int width = display_width_of_line(word, length, self->tab_width);
    /* In Markdown, a "\" at the end of a line is a line break. */
    bool can_break = line_start_allows_word(word, length, self->paragraph->is_markdown) &&
                    !(self->paragraph->is_markdown && self->last_character == '\\');
    if (self->has_word && can_break && self->width + spaces + width > self->margin)
    {
        linelist_add_moved(self->filled, &self->line);
        start_line(self, &self->paragraph->rest_prefix);
    }
    if (self->has_word)
    {
        runelist_add_repeat(&self->line, ' ', spaces);
        self->width += spaces;
    }
    runelist_add_range(&self->line, word, length);
    self->width += width;
    self->has_word = true;
    self->last_character = word[length - 1];
}

static void add_words_of_line(Filling *self, const RuneList *text, int start)
{
    int spaces = self->has_word ? 1 : 0;
    if (self->has_word && self->sentence_spaces == 2 && ends_sentence(self->line.data, self->line.length))
    {
        spaces = 2;
    }
    int i = line_start_skip_blanks(text->data, start, text->length);
    while (i < text->length)
    {
        int end = i;
        while (end < text->length && !line_start_is_blank(text->data[end]))
        {
            end++;
        }
        add_word(self, text->data + i, end - i, spaces);
        i = line_start_skip_blanks(text->data, end, text->length);
        spaces = i - end;
        for (int blank = end; blank < i; blank++)
        {
            if (text->data[blank] == '\t')
            {
                spaces = 1; /* the text moves, so a tab would no longer line anything up */
            }
        }
    }
}

void paragraph_fill(const Paragraph *self, const RuneList *lines, int margin, int tab_width, LineList *filled)
{
    Filling filling;
    filling.paragraph = self;
    filling.filled = filled;
    filling.margin = margin;
    filling.tab_width = tab_width;
    filling.last_character = 0;
    filling.sentence_spaces = find_sentence_spaces(self, lines);
    runelist_init(&filling.line);
    start_line(&filling, &self->first_prefix);
    for (int line = self->first_line; line <= self->last_line; line++)
    {
        add_words_of_line(&filling, &lines[line], self->text_starts.data[line - self->first_line]);
    }
    if (self->has_hard_break)
    {
        runelist_add_repeat(&filling.line, ' ', 2);
    }
    linelist_add_moved(filled, &filling.line);
    runelist_free(&filling.line);
}
