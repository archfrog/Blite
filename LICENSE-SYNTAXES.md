# Syntax files in Blite

Blite's executable holds syntax files by others, next to Blite's own. They are part of its [source
code](https://github.com/archfrog/Blite), unchanged, in the folders
[`nano-syntax`](https://github.com/archfrog/Blite/tree/main/nano-syntax) and
[`more-syntax`](https://github.com/archfrog/Blite/tree/main/more-syntax). The executable holds them without their comments, so this
file has the notices of their authors. Keep it with the executable when you pass it on.

They are free software, distributed under the **GNU General Public License**, version 3 or (at your option) any later version, as
Blite is; see [LICENSE](LICENSE). Some files name another license that is compatible with it.

## GNU nano

The files in `nano-syntax` are the syntax-highlighting definitions of [GNU nano](https://nano-editor.org/) 9.4, from the `syntax`
folder of its [source code](https://nano-editor.org/dist/). `debian.nanorc` is not in nano itself; it comes from Debian's nano
package.

- Copyright (C) 1999-2011, 2013-2016 Free Software Foundation, Inc.
- Copyright (C) 2014-2026 The contributors to GNU nano

## Improved Nano Syntax Highlighting Files

The files in `more-syntax` are a selection from [Improved Nano Syntax Highlighting
Files](https://github.com/galenguyer/nano-syntax-highlighting) by Galen Guyer and many contributors, version 2026.12.01. It
continues [the collection](https://github.com/scopatz/nanorc) that Anthony Scopatz started in 2010.

- Copyright (C) 2022+ Galen Guyer <galen@galenguyer.com>
- Copyright (C) 2014+ Anthony Scopatz et al.

## BSD licenses

Two files name a BSD license without its text, which is below:

- `more-syntax/kotlin.nanorc` comes from [kotkit](https://github.com/bjarneh/kotkit), under the BSD 2-Clause License: conditions 1
  and 2.
- `more-syntax/git.nanorc` is under the "new" BSD License: all three conditions.

> Redistribution and use in source and binary forms, with or without modification, are permitted provided that the following
> conditions are met:
>
> 1. Redistributions of source code must retain the above copyright notice, this list of conditions and the following disclaimer.
> 2. Redistributions in binary form must reproduce the above copyright notice, this list of conditions and the following disclaimer
>    in the documentation and/or other materials provided with the distribution.
> 3. Neither the name of the copyright holder nor the names of its contributors may be used to endorse or promote products derived
>    from this software without specific prior written permission.
>
> THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT
> NOT LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL
> THE COPYRIGHT HOLDER OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES
> (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS
> INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE
> OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.

## Authors

These files name their original authors. Those without a license are under the license of their collection.

| File | Syntax highlighting for | Original author | License |
| :-- | :-- | :-- | :-- |
| `nano-syntax/asm.nanorc` | assembler | Mike Frysinger | GPL version 3 or newer |
| `nano-syntax/autoconf.nanorc` | Autoconf | Benno Schulenberg | GPL version 3 or newer |
| `nano-syntax/awk.nanorc` | AWK scripts | Donnie Berkholz |  |
| `nano-syntax/changelog.nanorc` | Changelogs | Benno Schulenberg | GPL version 3 or newer |
| `nano-syntax/cmake.nanorc` | CMake files | Felipe Bugno |  |
| `nano-syntax/css.nanorc` | CSS files | Simon Rupf |  |
| `nano-syntax/extra/fortran.nanorc` | Fortran 90/95 | Pascal Gentil |  |
| `nano-syntax/extra/haskell.nanorc` | Haskell files | Alex Taber | GPL version 3 |
| `nano-syntax/extra/povray.nanorc` | POV-Ray files | Donnie Berkholz |  |
| `nano-syntax/extra/spec.nanorc` | RPM spec files | Asterios Dramis |  |
| `nano-syntax/go.nanorc` | Go | Robert Clausecker | CC0 (public domain) |
| `nano-syntax/groff.nanorc` | groff | Robert D. Goulding |  |
| `nano-syntax/guile.nanorc` | Guile Scheme | Mark Oteiza and Benno Schulenberg | GPL version 3 or newer |
| `nano-syntax/json.nanorc` | JSON files | Aapo Rantalainen | GPL version 3 or newer |
| `nano-syntax/lua.nanorc` | Lua | Matthew Wild | GPL version 3 or newer |
| `nano-syntax/man.nanorc` | man pages | Mike Frysinger | GPL version 3 or newer |
| `nano-syntax/markdown.nanorc` | Markdown files | Ryan Westlund and Benno Schulenberg | GPL version 3 or newer |
| `nano-syntax/nftables.nanorc` | the packet-filtering rules of Netfilter | Arturo Borrero González | GPL version 3 or newer |
| `nano-syntax/objc.nanorc` | C/C++/Obj-C files | Dave Geering |  |
| `nano-syntax/patch.nanorc` | patch and diff files | Mike Frysinger | GPL version 3 or newer |
| `nano-syntax/php.nanorc` | PHP | Mike Frysinger | GPL version 3 or newer |
| `nano-syntax/po.nanorc` | PO files | Benno Schulenberg | GPL version 3 or newer |
| `nano-syntax/ruby.nanorc` | Ruby | John M. Gabriele |  |
| `nano-syntax/sh.nanorc` | Bourne shell scripts | Mike Frysinger | GPL version 3 or newer |
| `nano-syntax/sql.nanorc` | (Postgres) SQL scripts | Devrim Gündüz |  |
| `nano-syntax/tcl.nanorc` | Tcl and Expect scripts | Mike Frysinger | GPL version 3 or newer |
| `nano-syntax/texinfo.nanorc` | Texinfo files | Benno Schulenberg | GPL version 3 or newer |
| `nano-syntax/xml.nanorc` | XML files | Josef Schugt |  |
| `nano-syntax/yaml.nanorc` | YAML files | Benno Schulenberg | GPL version 3 or newer |

## Other notices

These files have longer notices.

### `more-syntax/Brewfile.nanorc`

> - Brewfile.nanorc
> - Syntax highlighting for Homebrew Brewfiles
> - Author: tomkyle (https://github.com/tomkyle)

### `more-syntax/git.nanorc`

> This code is free software; you can redistribute it and/or modify it under the terms of the new BSD License.
>
> Copyright (c) 2010, Sebastian Staudt
>
> A nano configuration file to enable syntax highlighting of some Git specific files with the GNU nano text editor
> (http://www.nano-editor.org)

### `more-syntax/hcl.nanorc`

> Syntax highlighting for Hashicorp Terraform / HCL files.
>
> - See: https://github.com/hashicorp/hcl
> - Original author: John Boero
> - License: GPLv3 or newer

### `more-syntax/jrnl.nanorc`

> Syntax highlighting for Jrnl/Markdown files.
>
> - Original authors: Ryan Westlund and Benno Schulenberg
> - Copied Markdown and Modified for jrnl.sh: Bruce DuPlanty
> - License: GPL version 3 or newer

### `more-syntax/kotlin.nanorc`

> - Nano syntax file
> - Language: Kotlin
> - Maintainer: Bjarne Holen <bjarneholen@gmail.com>
> - Edited by: Ritiek Malhotra <ritiekmalhotra123@gmail.com>
> - Last Change: 2017 May 24
> - Copyright (c) 2014, Bjarne Holen

### `more-syntax/toml.nanorc`

> MIT License
>
> Copyright (c) 2017 Uninteresting Account
>
> Permission is hereby granted, free of charge, to any person obtaining a copy of this software and associated documentation files
> (the "Software"), to deal in the Software without restriction, including without limitation the rights to use, copy, modify,
> merge, publish, distribute, sublicense, and/or sell copies of the Software, and to permit persons to whom the Software is
> furnished to do so, subject to the following conditions:
>
> The above copyright notice and this permission notice shall be included in all copies or substantial portions of the Software.
>
> THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES
> OF MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE
> LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN
> CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.

### `more-syntax/x11basic.nanorc`

> Sytax highlighting for nano and pico for X11-Basic. (c) Markus Hoffmann 2019
>
> This file is part of X11-Basic, the basic interpreter for Unix/X
>
> X11-Basic is free software and comes with NO WARRANTY - read the file COPYING for details

### `nano-syntax/extra/ada.nanorc`

> Syntax highlighting for Ada.
>
> - Original author: Andreas K. Foerster
> - License: GPL version 3 or newer
>
> Language reference: http://www.ada-auth.org/standards/12rm/html/RM-TTL.html

### `nano-syntax/rust.nanorc`

> Syntax highlighting for Rust.
>
> - Copyright 2015 Luke Francl.
> - Licensed under GPL version 3 or newer.
