#ifndef BLITE_FILE_NAMES_H
#define BLITE_FILE_NAMES_H

#include <stdbool.h>

/*
 * True if `path` starts with the home folder's "~": "~" alone or followed by a separator ("/", or also "\\" on Windows). A name
 * such as "~notes.txt" is a file of that name, not the home folder.
 */
bool file_names_starts_with_home(const char *path);
/* "~/x" to the home folder's "x" (malloc'd copy otherwise, also of "~x"); see file_names_starts_with_home. */
char *file_names_expand_home(const char *name);
/*
 * The separator to add to a name typed at a file question, as completion does after a folder: the last one typed in it, or the
 * system's if none was (on Windows, `/` and `\\` both separate, and a user who types `/` keeps getting `/`).
 */
char file_names_typed_separator(const char *typed);
/*
 * A name typed at a file question as a path (malloc'd): `~` expanded, and a relative name taken from `folder`, the current
 * buffer's folder (NULL: the current folder, which the system uses anyway). A name with a drive ("C:x") is left to the system.
 */
char *file_names_from_answer(const char *name, const char *folder);
/*
 * A path as a message shows a name the user typed (malloc'd): relative to `folder` when it is inside it ("sub/a.txt"), else as
 * file_names_for_display shows it ("~/top.txt"). `folder` NULL: as file_names_for_display.
 */
char *file_names_shown_from(const char *path, const char *folder);
/*
 * A path as Blite's configuration files write it ("/" separators, "~" for the home folder: "~/notes/TODO.md") to a native
 * path (malloc'd). The "~" is the home folder as file_names_starts_with_home says; on Windows "/" becomes "\\".
 */
char *file_names_from_portable(const char *path);
/*
 * A full path as Blite shows it (malloc'd): "~" for the home folder, as in "~/notes/TODO.md", so that a file outside it stands
 * out; with the system's own separators ("~\notes\TODO.md" on Windows). Other paths are returned as they are.
 */
char *file_names_for_display(const char *full_path);
/*
 * Why the file `given` (as the user typed it, `~` expanded; `path` the name to look it up by) can't be found, for a command that
 * would have `verb` it ("deleted", "read"): "notes.txt doesn't exist." or "old/notes.txt can't be read: the folder old doesn't
 * exist." (malloc'd), made to fit `max_width` columns by shortening the paths (file_names_shorten), unless even short ones can't;
 * NULL if a file or folder of that name exists, so that the failure has another reason.
 */
char *file_names_missing_message(const char *given, const char *path, const char *verb, int max_width);
/*
 * Why `path` can't be a file: on Windows, a name Windows keeps for a device (CON, PRN, AUX, NUL, COM0 to COM9, LPT0 to LPT9,
 * CONIN$, CONOUT$, in any case, also with an extension or spaces after it, as Windows 10 takes "aux.txt" for AUX), or a path in
 * its device namespace (\\.\). Returns "AUX is a device in Windows, not a file.", the device named in capitals as DOS did
 * (malloc'd), or NULL if it can be a file, as every name can elsewhere.
 */
char *file_names_device_message(const char *path);
/*
 * A full path the way Blite's configuration files write it (malloc'd): "~/..." for a path in the home folder, and "/"
 * separators on every system.
 */
char *file_names_to_portable(const char *full_path);
/* True if two full paths name the same file (ignoring case on Windows). */
bool file_names_same_path(const char *first, const char *second);
/* Ordinal comparison, ignoring ASCII case on Windows (the order file lists are sorted in). */
int file_names_compare(const char *a, const char *b);
/*
 * A path made to fit `max_width` screen columns (malloc'd). A path that fits is returned whole. Otherwise folders after the first
 * one are replaced by "…", keeping as many of the last ones as fit ("/home/…/src/main.c"); if even "…/main.c" is too wide, the
 * file name's beginning is replaced by "…" ("…ain.c"). Empty if `max_width` is less than 1.
 */
char *file_names_shorten(const char *path, int max_width);
/* A full path as file_names_for_display shows it, made to fit `max_width` columns as file_names_shorten does (malloc'd). */
char *file_names_for_display_within(const char *full_path, int max_width);

#endif
