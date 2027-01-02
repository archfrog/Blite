# The .rpm package of a ready-made static executable. Built by tools/linux_packages.sh, which defines blite_version and
# blite_files (a folder with the files as they are installed).
%global debug_package %{nil}
%global _build_id_links none
%global __os_install_post %{nil}
%global _binary_payload w9.gzdio

Name:           blite
Version:        %{blite_version}
Release:        1
Summary:        Supercharged, portable BRIEF-style console editor in a single file
License:        GPL-3.0-or-later
URL:            https://brief-editor.org
AutoReqProv:    no
Suggests:       wl-clipboard
Suggests:       xclip

%description
Blite is a supercharged, portable BRIEF-style console editor in a single
file. It uses the keymap and behavior of BRIEF 3.1, the DOS programmer's
editor, and has multiple buffers, tiled windows, UTF-8, syntax coloring for
more than 120 languages and sessions.

Copying to and pasting from other programs needs wl-clipboard (Wayland) or
xclip (X11).

%install
mkdir -p %{buildroot}
cp -a %{blite_files}/. %{buildroot}/

%files
%attr(755, root, root) /usr/bin/blite
%attr(755, root, root) %dir /usr/share/doc/blite
%attr(644, root, root) %doc /usr/share/doc/blite/README.md
%attr(644, root, root) %doc /usr/share/doc/blite/CHANGELOG.md
%attr(644, root, root) %doc /usr/share/doc/blite/LICENSE-SYNTAXES.md
%attr(644, root, root) %license /usr/share/doc/blite/LICENSE
