---
paths:
  - "src/regex/**"
  - "src/highlighting/posix_regex.*"
  - "src/searching/**"
  - "tests/regex/**"
---

# The regex engine

`src/regex/` is blite's own backtracking engine: parser to AST (`regex_parser`), compiler to instructions (`regex_program`), and a
VM with an explicit backtrack stack (`regex`). A step limit (4,000,000) stands in for a timeout. It supports the .NET-flavored
syntax that `posix_regex.c` (nano's POSIX ERE dialect) and `brief_pattern_translator.c` (BRIEF's search patterns) produce: classes
and `\p{...}` categories, lookaround, lazy quantifiers, named groups (`(?P<paint>...)` marks the part to color), `(?i)`, `\G`,
backreferences. Its results must stay identical to .NET's on the regex test; any engine change needs `tests/regex/run.sh .`.
