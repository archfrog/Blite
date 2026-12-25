/*
 * Checks that the manual's checks ("blite --check-manual", which CI runs) find what they are meant to: it gives manual_check and
 * manual_check_keys a manual of its own, with one of each problem, in place of the manual embedded in Blite (manual_files.c is
 * left out of the build), and compares what they report with the list below. A check that stopped working would otherwise go on
 * saying "0 problems". "make test" builds and runs it. Exits with 0 if the problems found are exactly the expected ones.
 */
#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#include "foundation/string_list.h"
#include "help/manual.h"
#include "help/manual_files.h"

#define FILE_OF(name, text) { name, text, sizeof(text) }

static const char readme[] =
    "# The test manual\n"
    "- [Page A](a.md)\n"
    "- [Page C](c.md)\n"
    "- [Gone](gone.md)\n";

static const char page_a[] =
    "# Page A\n"
    "## Keys\n"
    "<!-- keys: F5 Up F11 -->\n"
    "A [bad link](c.md#no-such-section), a [good one](#again) and [another](c.md).\n"
    "\n"
    "| a | b |\n"
    "|---|---|\n"
    "| 1 |\n"
    "\n"
    "> quoted\n"
    "\n"
    "    indented code\n"
    "\n"
    "## Again\n"
    "<!-- keys: F5 -->\n"
    "F5 a second time.\n"
    "\n"
    "## Wide\n"
    "<!-- keys: C-PgUp C-PgDn C-Home C-End S-Home S-End M-Home M-End M-F10 C-F5 C-F6 S-F5 S-F6 -->\n"
    "Too many keys for one line.\n"
    "\n"
    "Some text.\n"
    "<!-- keys: Up -->\n"
    "\n"
    "<!-- a comment that never ends\n";

static const char page_b[] =
    "# Page B\n"
    "Not in the menu.\n";

static const char page_c[] =
    "# Page C\n"
    "```\n"
    "a code block that never ends\n";

const ManualFile manual_files[] =
{
    FILE_OF("README.md", readme),
    FILE_OF("a.md", page_a),
    FILE_OF("b.md", page_b),
    FILE_OF("c.md", page_c),
};

const int manual_file_count = (int)(sizeof(manual_files) / sizeof(manual_files[0]));

/* The keys that "have commands": F11 has none, so naming it is a problem, and F6 is named by no section. */
static const char *const bound_keys[] =
{
    "F5", "Up", "F6", "C-PgUp", "C-PgDn", "C-Home", "C-End", "S-Home", "S-End", "M-Home", "M-End", "M-F10", "C-F5", "C-F6",
    "S-F5", "S-F6",
};

static const char *const expected[] =
{
    "README.md:4: the link to \"gone.md\" leads nowhere",
    "a.md:8: a table row has 1 cell, but the header has 2",
    "a.md:10: block quotes (>) are not shown as such",
    "a.md:12: indented code is not shown as code: put it between fences (```)",
    "a.md:23: a keys comment must come right after a heading",
    "a.md:25: a comment that doesn't end",
    "a.md:4: the link to \"c.md#no-such-section\" leads nowhere",
    "b.md: the help menu (README.md) doesn't list this page",
    "c.md:2: a code block that doesn't end",
    "a.md:14: F5 is named by an earlier section too",
    "a.md:2: no command is bound to F11",
    "a.md:18: the keys line is 136 columns, more than the 68 that fit; split the section",
    "F6: no section of the manual names this key",
};

int main(void)
{
    Manual *manual = manual_new();
    StringList problems;
    strlist_init(&problems);
    manual_check(manual, &problems);
    StringList bound;
    strlist_init(&bound);
    for (size_t i = 0; i < sizeof(bound_keys) / sizeof(bound_keys[0]); i++)
        strlist_add(&bound, bound_keys[i]);
    manual_check_keys(manual, &bound, &problems);
    int expected_count = (int)(sizeof(expected) / sizeof(expected[0]));
    int failures = 0;
    for (int i = 0; i < problems.length; i++)
    {
        bool is_expected = false;
        for (int k = 0; k < expected_count && !is_expected; k++)
            is_expected = strcmp(problems.data[i], expected[k]) == 0;
        printf("%s  %s\n", is_expected ? "ok   " : "EXTRA", problems.data[i]);
        if (!is_expected)
            failures++;
    }
    for (int k = 0; k < expected_count; k++)
    {
        if (strlist_index_of(&problems, expected[k]) < 0)
        {
            printf("MISSING  %s\n", expected[k]);
            failures++;
        }
    }
    printf(failures == 0 ? "All checks passed.\n" : "%d checks failed.\n", failures);
    strlist_free(&bound);
    strlist_free(&problems);
    manual_free(manual);
    return failures == 0 ? 0 : 1;
}
