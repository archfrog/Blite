---
paths:
  - "nano-syntax/**"
  - "src/highlighting/**"
  - "src/navigation/**"
  - "tests/regex/**"
---

# Syntax coloring and nano

- Blite reads nano's `.nanorc` format. The order of loading: the user's folder (`~/.config/blite/syntax` or
  `%APPDATA%\blite\syntax`), the built-in syntaxes, then on Linux `/usr/share/nano` and `/usr/local/share/nano` (+ `extra`), then
  the bundled `nano-syntax/` next to the executable (+ `extra`), then `../share/blite/nano-syntax`.
- `nano-syntax/` holds **GNU nano 9.4's syntax files, unchanged** (the `syntax` folder of nano's own release), with nano's
  `COPYING` (GPL-3) and a `README.txt`. Keep it a coherent, unmodified copy of one nano release so updating stays simple: no local
  additions (for example, nano 9.x removed `elisp.nanorc` upstream and Mikael decided not to add it back). The one exception is
  `debian.nanorc` (apt's `sources.list`), from Debian's nano package. Arch's `/usr/share/nano-syntax-highlighting` is not nano's:
  it is a separate collection by someone else.
- **Updating nano-syntax:** copy in the new release's files (dereference symlinks, drop duplicates), keep `COPYING` and update
  `README.txt`, the README's credits section (version, copyright years) and CHANGELOG. Then `python3 tests/regex/extract.py
  nano-syntax src/highlighting/builtin_syntaxes.nanorc` to collect the patterns, merge them with the existing `patterns.txt` (keep
  the old ones too), regenerate `tests/regex/expected.out` with the .NET program in `tests/regex/cs/` if .NET and the C# source
  are available (without the C# source, give .NET the patterns as converted by `posix_regex_convert`, and check that it reproduces
  the old results first), and run `tests/regex/run.sh .`. Check `./blite --check-syntax` with the system's `/usr/share/nano` out
  of the way, since it is loaded first and can hide problems in the bundled files.
- The built-in syntaxes (`builtin_syntaxes.nanorc`: C#, PHP, C/C++, Go, Python, sh, Makefile, Markdown, JSON, XML/HTML, batch,
  PowerShell) are Blite's own. Don't copy distinctive patterns from nano's files into them (licensing, see "Licensing" in
  CLAUDE.md); short generic ones (a keyword list, a quoted string, trailing whitespace) are fine.
- `routine` lines in the syntax files feed Ctrl+G; the routine list is colored with the buffer's syntax colors.
