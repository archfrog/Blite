---
paths:
  - "nano-syntax/**"
  - "more-syntax/**"
  - "src/highlighting/**"
  - "src/navigation/**"
  - "tests/regex/**"
---

# Syntax coloring and nano

- Blite reads nano's `.nanorc` format. The order: the user's folder (`~/.config/blite/syntax`; on Windows also `syntax` next to
  `blite.exe` and `%APPDATA%\blite\syntax`), then the tree given with `--syntax-folder` (reversed name order, at most three levels
  of folders below it, hidden folders skipped), then the files embedded in the executable (`tools/gen_builtin.py` decides their
  order): `builtin_syntaxes.nanorc`, `nano-syntax/` (+ `extra`) and `more-syntax/`. An installed nano's files in `/usr/share/nano`
  are only read with `--syntax-folder` (before 2.0 they always were). All syntaxes are read at every start, which takes 2-3 ms;
  loading on demand was measured and found not worth it.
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
  the old results first), and run `tests/regex/run.sh .`. Run `make generate` and check `./blite --check-syntax`.
- `more-syntax/` is a selection from <https://github.com/galenguyer/nano-syntax-highlighting> (release 2026.12.01), files
  unchanged; its `README.txt` lists what was left out and why. It is read in reversed order of names because nano uses the last
  syntax that fits a file, Blite the first (`nginx` must beat `conf`). When updating: copy the same files plus new ones that add
  something, check that no pattern takes ordinary files or paths, and compare the patterns with .NET as above (they are not in
  `patterns.txt`). Give new names a title in `syntax_title.c`. To replace a file that colors badly, leave it out rather than
  editing it.
- The built-in syntaxes (`builtin_syntaxes.nanorc`: C#, PHP, C/C++, Go, TypeScript, Python, sh, Makefile, Markdown, JSON,
  XML/HTML, batch, PowerShell) are Blite's own. The license now allows taking patterns from the other files, but say so in a
  comment that names the file and its author if you do.
- `routine` lines in the syntax files feed Ctrl+G; the routine list is colored with the buffer's syntax colors.
