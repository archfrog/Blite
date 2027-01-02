#ifndef BLITE_WINDOWS_PATH_H
#define BLITE_WINDOWS_PATH_H

#ifdef _WIN32

#include <stdbool.h>
#include <wchar.h>

/*
 * Paths for the Windows API, long ones too. Windows refuses a path of MAX_PATH (260) characters or more, unless the registry's
 * LongPathsEnabled is set (which needs an administrator) and the program says in its manifest that it can take them, as
 * Blite's does. Without the setting, a path with the \\?\ prefix still works: it turns off Windows' own handling of the path, so
 * it must be absolute, with \ only, and without "." and "..". windows_path_for_api gives that form for a long path, which is
 * what every call in platform/ that hands a file's or folder's path to Windows uses.
 */

/* The longest path that Windows takes without the prefix everywhere: CreateDirectoryW's limit, 12 less than MAX_PATH. */
#define WINDOWS_PATH_SHORT_MAX 247

/*
 * `path` (UTF-8) as UTF-16 for a Windows call (malloc'd): as it is when it is short (at most WINDOWS_PATH_SHORT_MAX characters
 * as a full path) or has a \\?\ or \\.\ prefix already; otherwise its full path with the prefix, \\?\C:\... or, for a share,
 * \\?\UNC\server\share\....
 */
wchar_t *windows_path_for_api(const char *path);
/* True if `folder` is too long to be a program's current folder: MAX_PATH or more, with the \ that Windows adds at its end. */
bool windows_path_is_too_long_for_current_folder(const char *folder);

#endif

#endif
