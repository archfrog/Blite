#ifndef BLITE_FILE_SYSTEM_H
#define BLITE_FILE_SYSTEM_H

#include <stdbool.h>
#include <stddef.h>

#include "foundation/string_list.h"

/*
 * File and folder access with UTF-8 names on every platform (Windows names
 * are converted to and from UTF-16).
 */

bool fs_file_exists(const char *path);
/* True for an existing file the user cannot write: by its permissions, or its read-only attribute on Windows. */
bool fs_is_read_only(const char *path);
bool fs_directory_exists(const char *path);

/* What tells whether a file has been changed, without reading it. */
typedef struct FileStamp
{
    bool exists;        /* false for a missing file or a folder; the other fields are then 0 too */
    long long modified; /* when the file was last written, in the platform's own unit */
    long long size;
} FileStamp;

FileStamp fs_file_stamp(const char *path);
bool fs_same_stamp(const FileStamp *a, const FileStamp *b);
/* Reads a whole file; returns a malloc'd buffer (NUL-terminated) or NULL. */
char *fs_read_all(const char *path, size_t *length);
/* Writes a whole file; an existing file keeps its permissions. Returns 0 on success, else an errno-style code. */
int fs_write_all(const char *path, const char *data, size_t length);
/*
 * Copies a file as fs_save_file saves one: a failure leaves `to` as it was, never half written. The copy gets the
 * original's permissions (outside Windows). Returns 0, or -1 (see fs_last_error).
 */
int fs_copy_file(const char *from, const char *to);
/*
 * Saves a whole file so that a failure (a full disk, a power cut, Blite being killed) never leaves it half written: the data goes
 * to a new file in the same folder, which is flushed to the disk and then put in the file's place in one step. The file keeps its
 * permissions, owner and extended attributes (on Windows its attributes and security, through ReplaceFileW), and a link to it
 * stays a link. Where replacing would change what the file is (a hard link, an owner or attributes that can't be kept) or isn't
 * possible (the folder takes no new files), the file is written in place, as fs_write_all does, and flushed.
 * Returns 0, or -1 (see fs_last_error); on failure the file is as it was, unless it had to be written in place.
 */
int fs_save_file(const char *path, const char *data, size_t length);
/* A message for the last error of the functions above. */
const char *fs_last_error(void);

/*
 * The absolute form of a path (does not need to exist); malloc'd. On Windows without a \\?\ prefix (C:\..., \\server\...),
 * and with the long names of files and folders that have short ones (FOLDER~1), so that a file has one name.
 */
char *fs_full_path(const char *path);
/*
 * A path that finds the same file also when the current folder changes; malloc'd. Unlike fs_full_path it keeps ".." on Linux,
 * where "link/.." is the folder above the one the link points to.
 */
char *fs_fixed_path(const char *path);
/*
 * Makes a folder and the folders above it that are missing; those it makes can be entered only by the user (0700 on Linux; on
 * Windows the user's own folders are already private). Returns 0 if the folder is there afterwards, else -1 (see fs_last_error).
 */
int fs_create_private_folder(const char *path);
/* Changes the current folder; returns 0 or -1 (see fs_last_error). */
int fs_change_directory(const char *path);
/* Deletes a file; returns 0 or -1 (see fs_last_error), also when there is no such file. For a name the user gave. */
int fs_delete_file(const char *path);
/*
 * Deletes a file if there is one; returns 0 also when there was none, else -1 (see fs_last_error). For files that Blite keeps
 * itself, such as recovery files, which another Blite may have deleted already.
 */
int fs_delete_file_if_present(const char *path);
/* The current folder; malloc'd. */
char *fs_current_directory(void);
/* The folder of the running executable; malloc'd. */
char *fs_executable_directory(void);

/*
 * Lists the names in a folder (without "." and ".."). `folders` selects
 * folders (true) or other entries (false). Returns false if the folder cannot be read.
 */
bool fs_list_directory(const char *path, bool folders, StringList *names);

/* The path separator of the platform: '\\' on Windows, '/' elsewhere. */
char fs_separator(void);
bool fs_is_separator(char c);
/* Joins two path parts with the platform separator; malloc'd. */
char *fs_join(const char *folder, const char *name);
/* The last part of a path; points into `path`. */
const char *fs_file_name(const char *path);
/* The folder part of a path, without the trailing separator; malloc'd ("" if none). */
char *fs_directory_name(const char *path);
/* The folder a file is in, as a path that can be opened ("C:\\" for "C:\\x", where fs_directory_name gives "C:"); malloc'd. */
char *fs_folder_of(const char *path);
/* The file that a symbolic link leads to (malloc'd), or NULL if the path has no links in it. Always NULL on Windows. */
char *fs_link_target(const char *path);
bool fs_is_rooted(const char *path);
/*
 * `path` relative to `folder`, with ".." parts if it is outside it; a copy of `path` if they have nothing in common (another
 * drive on Windows). malloc'd.
 */
char *fs_relative_path(const char *folder, const char *path);
/*
 * True if `path` is inside `folder` or one of its subfolders (not `folder` itself). Both must be full paths without "." or
 * ".." parts, as fs_full_path makes them; names are compared as the platform does (ignoring case on Windows). Symbolic links
 * are not followed.
 */
bool fs_is_inside(const char *folder, const char *path);
/*
 * True for a folder that has none above it, with or without a separator at its end: "/" on POSIX; "C:\\", "\\" or a share
 * "\\\\server\\share" on Windows.
 */
bool fs_is_root(const char *folder);
/*
 * The folder above the full path `folder` (malloc'd), or NULL if it is a root: "/" on POSIX; "C:\\", "\\" or a share
 * "\\\\server\\share" on Windows. A drive's top folder is returned as "C:\\", not the drive-relative "C:".
 */
char *fs_parent_folder(const char *folder);
/* True if file names ignore case here (Windows). */
bool fs_ignores_case(void);

#endif
