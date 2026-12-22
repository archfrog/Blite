#include "manual.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "characters/display_width.h"
#include "foundation/memory.h"
#include "foundation/string_builder.h"
#include "manual_files.h"
#include "terminals/key_names.h"

struct Manual
{
    MarkdownPage **pages; /* owned */
    int page_count;
    ManualMenuEntry *menu; /* owned, with the labels */
    int menu_count;
};

/* The text of an embedded file, without the NULs between its string literals; malloc'd. */
static char *file_text(const ManualFile *file)
{
    char *text = mem_alloc(file->size + 1);
    size_t length = 0;
    for (size_t i = 0; i < file->size; i++)
    {
        if (file->text[i] != '\0')
        {
            text[length++] = file->text[i];
        }
    }
    text[length] = '\0';
    return text;
}

static bool is_outside_link(const char *target)
{
    return strstr(target, "://") != NULL || strncmp(target, "mailto:", 7) == 0;
}

/* The page a menu entry opens, from a list item that is a link to a page and nothing else; -1 if it isn't one. */
static int menu_page_of(const Manual *self, const MarkdownBlock *block)
{
    if (block->kind != MARKDOWN_LIST_ITEM || block->level != 0 || block->text.link_count != 1)
    {
        return -1;
    }
    const StyledLink *link = &block->text.links[0];
    if (link->start != 0 || link->length != block->text.text.length || is_outside_link(link->target) ||
        strchr(link->target, '#') != NULL)
    {
        return -1;
    }
    return manual_find_page(self, link->target);
}

static void read_menu(Manual *self)
{
    if (self->page_count == 0)
    {
        return;
    }
    const MarkdownPage *front = self->pages[0];
    for (int i = 0; i < markdown_page_block_count(front); i++)
    {
        const MarkdownBlock *block = markdown_page_block(front, i);
        int page = menu_page_of(self, block);
        if (page < 0)
        {
            continue;
        }
        self->menu = mem_realloc(self->menu, sizeof(ManualMenuEntry) * (size_t)(self->menu_count + 1));
        self->menu[self->menu_count].label = styled_text_utf8(&block->text);
        self->menu[self->menu_count].page = page;
        self->menu_count++;
    }
}

Manual *manual_new(void)
{
    Manual *self = mem_zalloc(sizeof(Manual));
    self->pages = mem_alloc(sizeof(MarkdownPage *) * (size_t)(manual_file_count > 0 ? manual_file_count : 1));
    for (int i = 0; i < manual_file_count; i++)
    {
        char *text = file_text(&manual_files[i]);
        self->pages[self->page_count++] = markdown_page_new(manual_files[i].name, text);
        free(text);
    }
    read_menu(self);
    return self;
}

void manual_free(Manual *self)
{
    if (self == NULL)
    {
        return;
    }
    for (int i = 0; i < self->page_count; i++)
    {
        markdown_page_free(self->pages[i]);
    }
    for (int i = 0; i < self->menu_count; i++)
    {
        free(self->menu[i].label);
    }
    free(self->pages);
    free(self->menu);
    free(self);
}

int manual_page_count(const Manual *self)
{
    return self->page_count;
}

const MarkdownPage *manual_page(const Manual *self, int page)
{
    return self->pages[page];
}

int manual_find_page(const Manual *self, const char *name)
{
    for (int i = 0; i < self->page_count; i++)
    {
        if (strcmp(markdown_page_name(self->pages[i]), name) == 0)
        {
            return i;
        }
    }
    return -1;
}

int manual_menu_count(const Manual *self)
{
    return self->menu_count;
}

const ManualMenuEntry *manual_menu_entry(const Manual *self, int index)
{
    return &self->menu[index];
}

void manual_sections(const Manual *self, int page, IntList *headings)
{
    intlist_clear(headings);
    const MarkdownPage *markdown = self->pages[page];
    for (int i = 0; i < markdown_page_block_count(markdown); i++)
    {
        const MarkdownBlock *block = markdown_page_block(markdown, i);
        if (block->kind == MARKDOWN_HEADING && block->level == 2)
        {
            intlist_add(headings, i);
        }
    }
}

HelpTopic manual_whole_page(const Manual *self, int page)
{
    HelpTopic topic;
    topic.page = page;
    topic.first = 0;
    topic.end = markdown_page_block_count(self->pages[page]);
    return topic;
}

HelpTopic manual_section(const Manual *self, int page, int heading)
{
    const MarkdownPage *markdown = self->pages[page];
    int level = markdown_page_block(markdown, heading)->level;
    HelpTopic topic;
    topic.page = page;
    topic.first = heading;
    topic.end = heading + 1;
    while (topic.end < markdown_page_block_count(markdown))
    {
        const MarkdownBlock *block = markdown_page_block(markdown, topic.end);
        if (block->kind == MARKDOWN_HEADING && block->level <= level)
        {
            break;
        }
        topic.end++;
    }
    return topic;
}

char *manual_topic_title(const Manual *self, HelpTopic topic)
{
    const MarkdownPage *markdown = self->pages[topic.page];
    if (topic.first < topic.end && markdown_page_block(markdown, topic.first)->kind == MARKDOWN_HEADING)
    {
        return styled_text_utf8(&markdown_page_block(markdown, topic.first)->text);
    }
    for (int i = 0; i < markdown_page_block_count(markdown); i++)
    {
        if (markdown_page_block(markdown, i)->kind == MARKDOWN_HEADING)
        {
            return styled_text_utf8(&markdown_page_block(markdown, i)->text);
        }
    }
    return mem_strdup(markdown_page_name(markdown));
}

bool manual_resolve_link(const Manual *self, int page, const char *target, HelpTopic *topic)
{
    if (is_outside_link(target))
    {
        return false;
    }
    const char *hash = strchr(target, '#');
    size_t name_length = hash != NULL ? (size_t)(hash - target) : strlen(target);
    int target_page = page;
    if (name_length > 0)
    {
        char *name = mem_strndup(target, name_length);
        target_page = manual_find_page(self, name);
        free(name);
    }
    if (target_page < 0)
    {
        return false;
    }
    if (hash == NULL || hash[1] == '\0')
    {
        *topic = manual_whole_page(self, target_page);
        return true;
    }
    int heading = markdown_page_find_anchor(self->pages[target_page], hash + 1);
    if (heading < 0)
    {
        return false;
    }
    *topic = manual_section(self, target_page, heading);
    return true;
}

/* The section of `page` whose keys name `key`; false if none does. */
static bool find_key_on_page(const Manual *self, int page, const char *key, HelpTopic *topic)
{
    const MarkdownPage *markdown = self->pages[page];
    for (int i = 0; i < markdown_page_block_count(markdown); i++)
    {
        const MarkdownBlock *block = markdown_page_block(markdown, i);
        if (block->kind == MARKDOWN_HEADING && strlist_index_of(&block->keys, key) >= 0)
        {
            *topic = manual_section(self, page, i);
            return true;
        }
    }
    return false;
}

bool manual_find_key(const Manual *self, const char *key, HelpTopic *topic)
{
    for (int i = 0; i < self->menu_count; i++)
    {
        if (find_key_on_page(self, self->menu[i].page, key, topic))
        {
            return true;
        }
    }
    for (int page = 0; page < self->page_count; page++)
    {
        if (find_key_on_page(self, page, key, topic))
        {
            return true;
        }
    }
    return false;
}

static void check_links(const Manual *self, int page, const MarkdownBlock *block, const StyledText *text, StringList *problems)
{
    for (int i = 0; i < text->link_count; i++)
    {
        HelpTopic topic;
        const char *target = text->links[i].target;
        if (is_outside_link(target) || manual_resolve_link(self, page, target, &topic))
        {
            continue;
        }
        StringBuilder message;
        sb_init(&message);
        sb_append_format(&message, "%s:%d: the link to \"%s\" leads nowhere", markdown_page_name(self->pages[page]), block->line,
                         target);
        strlist_add_owned(problems, sb_take(&message));
    }
}

/* Reports keys named by more than one section: key-specific help would only find the first. */
static void check_keys(const Manual *self, StringList *problems)
{
    StringList seen;
    strlist_init(&seen);
    for (int page = 0; page < self->page_count; page++)
    {
        const MarkdownPage *markdown = self->pages[page];
        for (int i = 0; i < markdown_page_block_count(markdown); i++)
        {
            const MarkdownBlock *block = markdown_page_block(markdown, i);
            for (int k = 0; k < block->keys.length; k++)
            {
                if (strlist_index_of(&seen, block->keys.data[k]) < 0)
                {
                    strlist_add(&seen, block->keys.data[k]);
                    continue;
                }
                StringBuilder message;
                sb_init(&message);
                sb_append_format(&message, "%s:%d: %s is named by an earlier section too", markdown_page_name(markdown),
                                 block->line, block->keys.data[k]);
                strlist_add_owned(problems, sb_take(&message));
            }
        }
    }
    strlist_free(&seen);
}

void manual_check(const Manual *self, StringList *problems)
{
    for (int page = 0; page < self->page_count; page++)
    {
        const MarkdownPage *markdown = self->pages[page];
        const StringList *page_problems = markdown_page_problems(markdown);
        for (int i = 0; i < page_problems->length; i++)
        {
            strlist_add(problems, page_problems->data[i]);
        }
        for (int i = 0; i < markdown_page_block_count(markdown); i++)
        {
            const MarkdownBlock *block = markdown_page_block(markdown, i);
            check_links(self, page, block, &block->text, problems);
            for (int cell = 0; cell < block->rows * block->columns; cell++)
            {
                check_links(self, page, block, &block->cells[cell], problems);
            }
        }
        bool is_in_menu = page == 0;
        for (int i = 0; i < self->menu_count && !is_in_menu; i++)
        {
            is_in_menu = self->menu[i].page == page;
        }
        if (!is_in_menu)
        {
            StringBuilder message;
            sb_init(&message);
            sb_append_format(&message, "%s: the help menu (README.md) doesn't list this page", markdown_page_name(markdown));
            strlist_add_owned(problems, sb_take(&message));
        }
    }
    check_keys(self, problems);
}

/* The length of a key name's modifiers ("M-" in "M-5", "C-M-" in "C-M-5") if one digit follows them; else -1. */
static int digit_key_prefix(const char *key)
{
    int prefix = 0;
    while ((key[prefix] == 'C' || key[prefix] == 'M' || key[prefix] == 'S') && key[prefix + 1] == '-')
    {
        prefix += 2;
    }
    bool is_digit = key[prefix] >= '0' && key[prefix] <= '9' && key[prefix + 1] == '\0';
    return is_digit ? prefix : -1;
}

/* True if `keys` holds all ten keys of `prefix` ("M-") and a digit. */
static bool has_every_digit(const StringList *keys, const char *prefix, int prefix_length)
{
    for (char digit = '0'; digit <= '9'; digit++)
    {
        char name[16];
        snprintf(name, sizeof(name), "%.*s%c", prefix_length, prefix, digit);
        if (strlist_index_of(keys, name) < 0)
        {
            return false;
        }
    }
    return true;
}

/* The keys line of blocks `first` to `end` of `page`, or NULL if they name no keys; malloc'd. */
static char *keys_line(const MarkdownPage *page, int first, int end)
{
    StringList keys;
    strlist_init(&keys);
    for (int i = first; i < end; i++)
    {
        const MarkdownBlock *block = markdown_page_block(page, i);
        for (int k = 0; k < block->keys.length; k++)
        {
            strlist_add(&keys, block->keys.data[k]);
        }
    }
    if (keys.length == 0)
    {
        strlist_free(&keys);
        return NULL;
    }
    StringBuilder line;
    sb_init(&line);
    sb_append(&line, "Keys: ");
    StringList shown;
    strlist_init(&shown);
    for (int i = 0; i < keys.length; i++)
    {
        const char *key = keys.data[i];
        int prefix_length = digit_key_prefix(key);
        char *display;
        if (prefix_length >= 0 && has_every_digit(&keys, key, prefix_length))
        {
            char name[16];
            snprintf(name, sizeof(name), "%.*sdigit", prefix_length, key);
            display = key_names_display_name(name);
        }
        else
        {
            display = key_names_display_name(key);
        }
        if (strlist_index_of(&shown, display) < 0)
        {
            sb_append(&line, shown.length > 0 ? ", " : "");
            sb_append(&line, display);
            strlist_add(&shown, display);
        }
        free(display);
    }
    strlist_free(&shown);
    strlist_free(&keys);
    return sb_take(&line);
}

/* Adds a problem if the keys line of block `index` (a heading) is too wide for the help's frame. */
static void check_keys_width(const MarkdownPage *page, int index, StringList *problems)
{
    char *line = keys_line(page, index, index + 1);
    if (line == NULL)
    {
        return;
    }
    int width = display_width_of_text(line);
    if (width > MANUAL_KEYS_MAX_WIDTH)
    {
        StringBuilder message;
        sb_init(&message);
        sb_append_format(&message, "%s:%d: the keys line is %d columns, more than the %d that fit; split the section",
                         markdown_page_name(page), markdown_page_block(page, index)->line, width, MANUAL_KEYS_MAX_WIDTH);
        strlist_add_owned(problems, sb_take(&message));
    }
    free(line);
}

char *manual_topic_keys(const Manual *self, HelpTopic topic)
{
    return keys_line(self->pages[topic.page], topic.first, topic.end);
}

void manual_check_keys(const Manual *self, const StringList *bound, StringList *problems)
{
    StringList named;
    strlist_init(&named);
    for (int page = 0; page < self->page_count; page++)
    {
        const MarkdownPage *markdown = self->pages[page];
        for (int i = 0; i < markdown_page_block_count(markdown); i++)
        {
            const MarkdownBlock *block = markdown_page_block(markdown, i);
            check_keys_width(markdown, i, problems);
            for (int k = 0; k < block->keys.length; k++)
            {
                const char *key = block->keys.data[k];
                strlist_add(&named, key);
                if (strlist_index_of(bound, key) >= 0)
                {
                    continue;
                }
                StringBuilder message;
                sb_init(&message);
                sb_append_format(&message, "%s:%d: no command is bound to %s", markdown_page_name(markdown), block->line, key);
                strlist_add_owned(problems, sb_take(&message));
            }
        }
    }
    for (int i = 0; i < bound->length; i++)
    {
        if (strlist_index_of(&named, bound->data[i]) >= 0)
        {
            continue;
        }
        StringBuilder message;
        sb_init(&message);
        sb_append_format(&message, "%s: no section of the manual names this key", bound->data[i]);
        strlist_add_owned(problems, sb_take(&message));
    }
    strlist_free(&named);
}
