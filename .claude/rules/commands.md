---
paths:
  - "src/commands/**"
  - "src/core/editor.*"
  - "src/editing/keymap.*"
  - "src/dialogs/help_text.c"
---

# Adding a command

Commands live in `src/commands/` in groups (`cursor_commands`,
`block_commands`, ...). A group is a struct whose first field is the
`Editor *`. Its commands are `static void name(void *context)` functions,
bound in the group's `x_register(group, keymap)` with
`keymap_bind(keymap, "M-j", function, group)`. Groups are created, registered
and freed in `src/core/editor.c`. Extended commands (F10) are in
`extended_commands.c`. Update the help text (`src/dialogs/help_text.c`,
shown by Alt+H) and README.md when a key or command is added or changed.
