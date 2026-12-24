# Search and translate

## Searching
<!-- keys: F5 M-s M-F5 S-F5 -->

F5, or Alt+S, asks for a pattern and searches forward from the cursor; Alt+F5 searches backward. Shift+F5 searches again, in the
direction of the last search. The match is highlighted and the cursor goes to its start.

The question shows the last pattern, so Enter alone searches for it again; an emptied question ends the search, as Esc does. Up
brings back the earlier patterns; searching and translating share them.

## Translating
<!-- keys: F6 M-t M-F6 S-F6 -->

F6, or Alt+T, asks for a pattern and a replacement, and then for each match: `Change [Yes|No|Global|One]?`. Yes changes it and goes
on, No goes on without changing it, Global changes this one and all the others without asking, and One changes this one and
stops. Alt+F6 translates backward, and Shift+F6 translates again. As in searching, an emptied pattern ends the command, but an
empty replacement is an answer: the matches are deleted.

In the replacement, `\0` to `\9` stand for what the `{ }` groups of the pattern matched: see
[Regular expressions](#regular-expressions).

## Case and regular expressions
<!-- keys: C-F5 C-F6 -->

Searches tell capital letters from small ones, and the pattern is a regular expression, as in BRIEF. Ctrl+F5 turns case
sensitivity off and on, and Ctrl+F6 regular expressions; without them the pattern is the text itself.

## Regular expressions

Blite uses BRIEF's regular expressions:

| Pattern | Matches |
| :-- | :-- |
| `?` | Any character |
| `*` | Any characters, as few as possible |
| `@` | The item before, zero or more times |
| `+` | The item before, one or more times |
| `<` or `%` | The start of a line |
| `>` or `$` | The end of a line |
| `[abc]`, `[a-z]` | One of the characters |
| `[~abc]` | A character that is not one of them |
| `a\|b` | Either item |
| `{ }` | A group, for `\0` to `\9` in the replacement |
| `\c` | Where the cursor goes after the match |
| `\t`, `\n`, `\xHH` | A tab, a line break, the character HH (hexadecimal) |
| `\` and another character | That character itself, such as `\?` |

Matching is minimal, as in BRIEF: `a*b` matches from an `a` to the nearest `b`.

## In a marked block

With a marked block, search and translate stay inside it; without a mark they use the whole buffer. The first search or translate
locks the block: it stays the same when the cursor moves, so you can search it again, also after a mistake. Press Esc to remove
it.
