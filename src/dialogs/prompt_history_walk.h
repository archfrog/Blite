#ifndef BLITE_PROMPT_HISTORY_WALK_H
#define BLITE_PROMPT_HISTORY_WALK_H

#include "foundation/string_list.h"

/*
 * Up and Down at a prompt, through the earlier answers of one kind (oldest first). The first Up keeps the text the prompt showed
 * (an answer filled in, or one begun) and skips an answer equal to it, so that every press shows something new; Up stops at the
 * oldest answer, and Down past the newest brings the kept text back. Mikael's choice; BRIEF 3.1 also skipped it, but went round
 * in a ring and lost the text typed.
 */
typedef struct PromptHistoryWalk
{
    const StringList *answers; /* not owned; must outlive the walk and not change during it */
    int index;                 /* the answer shown; kept_at while the kept text is shown again */
    int kept_at;               /* where the kept text stands in the walk: answers->length, or one less if the newest equals it */
    char *kept;                /* the text from before the first Up (owned), or NULL before it */
} PromptHistoryWalk;

void prompt_history_walk_init(PromptHistoryWalk *self, const StringList *answers);
void prompt_history_walk_free(PromptHistoryWalk *self);
/*
 * The text to show for Up, given the text shown now (`shown`), or NULL if there is no older answer. The result is valid until the
 * walk's next call.
 */
const char *prompt_history_walk_older(PromptHistoryWalk *self, const char *shown);
/* The text to show for Down, or NULL if no earlier answer is shown. Valid as above. */
const char *prompt_history_walk_newer(PromptHistoryWalk *self);

#endif
