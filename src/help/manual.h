#ifndef BLITE_MANUAL_H
#define BLITE_MANUAL_H

#include <stdbool.h>

#include "foundation/int_list.h"
#include "foundation/string_list.h"
#include "markdown_page.h"

/*
 * The manual, as the help shows it: the pages of manual/ embedded in Blite (manual_files.h). The front page, README.md, lists
 * the others: each of its list items that is a link to a page and nothing else is an entry of the help menu, in that order. A
 * page's sections (its ## headings) are the topics of its own menu.
 */
typedef struct Manual Manual;

/*
 * The widest a topic's keys line may be (manual_topic_keys): what fits in the bottom of the help's frame (76 columns) on an
 * 80-column screen, beside its scroll arrow. --check-manual reports a section whose keys need more.
 */
#define MANUAL_KEYS_MAX_WIDTH 68

/* What the help shows at a time: blocks `first` to `end` (not included) of a page. */
typedef struct HelpTopic
{
    int page;
    int first;
    int end;
} HelpTopic;

/* An entry of the help menu: its label, and the page it opens; the label is owned by the manual. */
typedef struct ManualMenuEntry
{
    char *label;
    int page;
} ManualMenuEntry;

/* Reads the embedded pages. */
Manual *manual_new(void);
void manual_free(Manual *self);

int manual_page_count(const Manual *self);
const MarkdownPage *manual_page(const Manual *self, int page);
/* The index of the page named `name` ("cursor.md"), or -1. */
int manual_find_page(const Manual *self, const char *name);

int manual_menu_count(const Manual *self);
const ManualMenuEntry *manual_menu_entry(const Manual *self, int index);
/* Fills `headings` with the block indexes of a page's sections (## headings), in order. */
void manual_sections(const Manual *self, int page, IntList *headings);

/* All of a page. */
HelpTopic manual_whole_page(const Manual *self, int page);
/* The section that starts at the heading `heading` of `page`: up to the next heading of its level or a higher one. */
HelpTopic manual_section(const Manual *self, int page, int heading);
/* The title of a topic: its heading, or else its page's first heading, or else the page's name; malloc'd. */
char *manual_topic_title(const Manual *self, HelpTopic topic);
/*
 * The topic a link on `page` leads to: "blocks.md" (all of it), "blocks.md#marking" or "#marking" (a section). Returns false for
 * a link outside the manual ("https://...") or one that leads nowhere.
 */
bool manual_resolve_link(const Manual *self, int page, const char *target, HelpTopic *topic);
/* The section whose "keys:" comment names `key` ("M-Left"), in the order of the menu; false if there is none. */
/*
 * The keys the "keys:" comments of a topic name, as the help shows them: "Keys: Alt+Left, Alt+Right"; ten keys that differ only
 * in their digit, such as Alt+0 to Alt+9, as one ("Alt+digit"). NULL if the topic names no keys; else malloc'd.
 */
char *manual_topic_keys(const Manual *self, HelpTopic topic);
bool manual_find_key(const Manual *self, const char *key, HelpTopic *topic);

/* Adds what is wrong with the manual to `problems`: what the help can't show, links that lead nowhere, pages not in the menu. */
void manual_check(const Manual *self, StringList *problems);
/*
 * Adds to `problems` the keys of `keys:` comments that aren't among `bound` (keymap names), those of `bound` none names, and
 * sections whose keys line is wider than MANUAL_KEYS_MAX_WIDTH.
 */
void manual_check_keys(const Manual *self, const StringList *bound, StringList *problems);

#endif
