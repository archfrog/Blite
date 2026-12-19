More syntax files
=================

These .nanorc files are part of "Improved Nano Syntax Highlighting Files" by
Galen Guyer and many contributors, version 2026.12.01, unchanged:

    https://github.com/galenguyer/nano-syntax-highlighting

It continues the collection that Anthony Scopatz started in 2010
(https://github.com/scopatz/nanorc). They are embedded in Blite (BRIEF Lite),
which uses them only for files that its own syntaxes and those of GNU nano (in
"nano-syntax") don't know.

Copyright (C) 2022+ Galen Guyer <galen@galenguyer.com>
Copyright (C) 2014+ Anthony Scopatz et al.

They are free software, distributed under the GNU General Public License,
version 3 or (at your option) any later version; see the files LICENSE (the
collection's own notice) and COPYING (the text of the license). Some files name
other authors, and licenses that are compatible with it, in their comments.

Left out of the collection:
- Languages that Blite or GNU nano already has: arduino, asm, awk, batch, c,
  cmake, csharp, email, fortran, go, haskell, html, java, js, json, jsonc, lua,
  makefile, man, nanorc, ocaml, patch, perl, po, pov, powershell, python,
  rpmspec, rust, tcl, ts, yaml.
- Second copies of the same file: gitcommit (as git), html.j2 (as twig) and
  zshrc (as zsh).
- erb and octave: it is not clear which license they have.
- tex: it takes every path with "bib" or "cls" in it; v: it takes .csv files.
- colortest: not a language.

"make generate" embeds the files. Your own .nanorc files belong in ~/.config/blite/syntax (on Windows
%USERPROFILE%\.config\blite\syntax), not here.
