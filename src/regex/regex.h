#ifndef BLITE_REGEX_H
#define BLITE_REGEX_H

/*
 * blite's own regular expression engine: a backtracking matcher over code
 * points, with the .NET syntax that nano patterns and BRIEF patterns are
 * translated to (see regex_parser.h). Matching gives up after a step limit,
 * like .NET's match timeout, so a pathological pattern cannot hang the editor.
 */
typedef struct Regex Regex;

#define REGEX_IGNORE_CASE 1
/* ^ and $ also match at line breaks (\n) inside the text. */
#define REGEX_MULTILINE 2

typedef struct RegexMatch
{
    int success;
    int timed_out;
    int group_count; /* including group 0 */
    int *spans;      /* start, end of each group; -1 if the group did not take part */
} RegexMatch;

/* Compiles a pattern (UTF-8). Returns NULL on error; *error (if not NULL) gets a static message. */
Regex *regex_compile(const char *pattern, int options, const char **error);
void regex_free(Regex *regex);

/* Number of capturing groups, not counting group 0. */
int regex_group_count(const Regex *regex);
/* The number of a named group, or -1. */
int regex_group_number(const Regex *regex, const char *name);

void regex_match_init(RegexMatch *match, const Regex *regex);
void regex_match_free(RegexMatch *match);
int regex_match_start(const RegexMatch *match, int group);
int regex_match_end(const RegexMatch *match, int group);
int regex_match_found(const RegexMatch *match, int group);

/*
 * Finds the first match in text[begin..end) at or after `start`. As with .NET's
 * Regex.Match(text, begin, length), the window is the whole input: ^, \A, $ and
 * look-behind do not see outside it; \G is `start`. Returns match->success.
 */
int regex_search(const Regex *regex, const int *text, int begin, int end, int start, RegexMatch *match);

/* Appends `text` (UTF-8) with every regex metacharacter escaped, like .NET's Regex.Escape. */
struct StringBuilder;
void regex_escape(const char *text, struct StringBuilder *output);

/* Convenience: the whole array as input, searching from `start`. */
int regex_match(const Regex *regex, const int *text, int length, int start, RegexMatch *match);

#endif
