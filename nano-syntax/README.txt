Syntax files from GNU nano 9.2
==============================

These .nanorc files are the syntax-highlighting definitions of GNU nano 9.2,
unchanged, as installed by Ubuntu 26.10's nano package in /usr/share/nano
(the "extra" folder is /usr/share/nano/extra). blite (BRIEF Lite) reads them
to color some 40 languages beyond its built-in ones.

As in Ubuntu, haskell.nanorc and debian.nanorc (apt's sources.list files)
are at the top level, so they are used; the files in "extra" are too.
debian.nanorc comes from Debian's nano package.

Copyright (C) 1999-2011, 2013-2016 Free Software Foundation, Inc.
Copyright (C) 2014-2026 The contributors to GNU nano

They are free software, distributed under the GNU General Public License,
version 3 or (at your option) any later version; see the file COPYING.
Some files name their original authors in their headers.

GNU nano: https://nano-editor.org/
Source code (including these files): https://nano-editor.org/dist/

Keep this folder next to the blite executable (on Linux it may also be
placed in /usr/local/share/blite/nano-syntax when blite is installed in
/usr/local/bin). Your own .nanorc files belong in ~/.config/blite/syntax
(Linux) or %APPDATA%\blite\syntax (Windows), not here.
