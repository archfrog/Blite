---
paths:
  - "src/commands/**"
  - "src/core/editor.*"
  - "src/editing/keymap.*"
  - "manual/**"
---

# Adding a command

Commands live in `src/commands/` in groups (`cursor_commands`, `block_commands`, ...). A group is a struct whose first field is the
`Editor *`. Its commands are `static void name(void *context)` functions, bound in the group's `x_register(group, keymap)` with
`keymap_bind(keymap, "M-j", function, group)`. Groups are created, registered and freed in `src/core/editor.c`. Extended commands
(F10) are in `extended_commands.c`. Update the manual (`manual/`, shown by Alt+H; then `make generate`) when a key or command is
added or changed, and README.md's feature lists for a new feature. A new key goes in the `<!-- keys: ... -->` comment of the
section that describes it, and in the quick reference (`manual/keys.md`); `./blite --check-manual` lists keys that no section
names.
