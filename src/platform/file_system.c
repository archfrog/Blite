#include "file_system.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "foundation/memory.h"
#include "foundation/string_builder.h"
#include "platform/error_reason.h"
#include "platform/system_errors.h"
#include "platform/wide_text.h"
#include "platform/windows_path.h"

#ifdef _WIN32
#include <windows.h>
#else
#include <dirent.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>
#ifdef __linux__
#include <sys/xattr.h>
#endif
#endif

/* Why the last call that failed did (error_reason.h); process-wide, as errno is (system_errors.h). */
static char last_error[512] = "";

static void remember_error(int code)
{
    snprintf(last_error, sizeof(last_error), "%s", error_reason_of_errno(code).text);
}

const char *fs_last_error(void)
{
    return last_error;
}

char fs_separator(void)
{
#ifdef _WIN32
    return '\\';
#else
    return '/';
#endif
}

bool fs_is_separator(char c)
{
#ifdef _WIN32
    return c == '\\' || c == '/';
#else
    return c == '/';
#endif
}

bool fs_ignores_case(void)
{
#ifdef _WIN32
    return true;
#else
    return false;
#endif
}

#ifdef _WIN32

static FILE *open_file(const char *path, const char *mode)
{
    wchar_t *wide_path = windows_path_for_api(path);
    wchar_t *wide_mode = wide_text_from_utf8(mode);
    FILE *file = _wfopen(wide_path, wide_mode);
    free(wide_path);
    free(wide_mode);
    return file;
}

/* Closes a file that was only looked at (`path`, or NULL when not at hand); a failure is reported. */
static void close_handle(HANDLE file, const char *path)
{
    if (!CloseHandle(file))
        SYSTEM_ERROR_WINDOWS("CloseHandle", path);
}

bool fs_file_exists(const char *path)
{
    wchar_t *wide_path = windows_path_for_api(path);
    DWORD attributes = GetFileAttributesW(wide_path);
    free(wide_path);
    return attributes != INVALID_FILE_ATTRIBUTES && (attributes & FILE_ATTRIBUTE_DIRECTORY) == 0;
}

/*
 * True for a file the user may not write: one with the read-only attribute, or one whose permissions deny it, which only opening
 * it for writing tells (Samba, for one, does not set the attribute). A file in use by another program is not read-only.
 */
static bool is_read_only(const wchar_t *wide_path)
{
    DWORD attributes = GetFileAttributesW(wide_path);
    if (attributes == INVALID_FILE_ATTRIBUTES || (attributes & FILE_ATTRIBUTE_DIRECTORY) != 0)
        return false;
    if ((attributes & FILE_ATTRIBUTE_READONLY) != 0)
        return true;
    HANDLE file = CreateFileW(wide_path, FILE_WRITE_DATA, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL,
                              OPEN_EXISTING, 0, NULL);
    if (file == INVALID_HANDLE_VALUE)
    {
        DWORD error = GetLastError();
        return error == ERROR_ACCESS_DENIED || error == ERROR_WRITE_PROTECT;
    }
    close_handle(file, NULL);
    return false;
}

bool fs_is_read_only(const char *path)
{
    wchar_t *wide_path = windows_path_for_api(path);
    bool read_only = is_read_only(wide_path);
    free(wide_path);
    return read_only;
}

bool fs_directory_exists(const char *path)
{
    wchar_t *wide_path = windows_path_for_api(path);
    DWORD attributes = GetFileAttributesW(wide_path);
    free(wide_path);
    return attributes != INVALID_FILE_ATTRIBUTES && (attributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
}

FileStamp fs_file_stamp(const char *path)
{
    FileStamp stamp = { false, 0, 0 };
    WIN32_FILE_ATTRIBUTE_DATA data;
    wchar_t *wide_path = windows_path_for_api(path);
    BOOL found = GetFileAttributesExW(wide_path, GetFileExInfoStandard, &data);
    free(wide_path);
    if (found && (data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) == 0)
    {
        stamp.exists = true;
        stamp.modified = ((long long)data.ftLastWriteTime.dwHighDateTime << 32) | data.ftLastWriteTime.dwLowDateTime;
        stamp.size = ((long long)data.nFileSizeHigh << 32) | data.nFileSizeLow;
    }
    return stamp;
}

/* Remembers why a Windows call failed, from GetLastError()'s `code`: the reason alone, as on Linux; the caller names the file. */
static void remember_windows_error(DWORD code)
{
    snprintf(last_error, sizeof(last_error), "%s", error_reason_of_windows((unsigned long)code).text);
}

/* Writes all of `data` to an open file and flushes it to the disk; returns 0, or -1 with GetLastError set. */
static int write_handle(HANDLE file, const char *data, size_t length)
{
    while (length > 0)
    {
        DWORD chunk = length > 0x40000000 ? 0x40000000 : (DWORD)length;
        DWORD written = 0;
        if (!WriteFile(file, data, chunk, &written, NULL))
            return -1;
        data += written;
        length -= written;
    }
    return FlushFileBuffers(file) ? 0 : -1;
}

/* Writes the file over its old contents, keeping its attributes, and flushes it to the disk; returns 0 or -1. */
static int save_in_place(const wchar_t *wide_path, const char *data, size_t length)
{
    HANDLE file = CreateFileW(wide_path, GENERIC_WRITE, 0, NULL, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (file == INVALID_HANDLE_VALUE)
    {
        remember_windows_error(GetLastError());
        return -1;
    }
    bool failed = !SetEndOfFile(file) || write_handle(file, data, length) != 0;
    if (failed)
        remember_windows_error(GetLastError());
    if (!CloseHandle(file) && !failed) /* the text may not all be on the disk: the save failed */
    {
        remember_windows_error(GetLastError());
        failed = true;
    }
    return failed ? -1 : 0;
}

/*
 * True if the file has more than one name (hard links): replacing it would leave the other names with the old contents. On a
 * network share, Windows can say that there is one name when there are more (seen with Samba 4.25).
 */
static bool has_several_names(const wchar_t *wide_path)
{
    HANDLE file = CreateFileW(wide_path, 0, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL, OPEN_EXISTING, 0, NULL);
    if (file == INVALID_HANDLE_VALUE)
        return false;
    BY_HANDLE_FILE_INFORMATION information;
    bool several = GetFileInformationByHandle(file, &information) && information.nNumberOfLinks > 1;
    close_handle(file, NULL);
    return several;
}

/*
 * Writes the new file next to the old one and puts it in its place, with ReplaceFileW for an existing file (which keeps its
 * attributes, security and creation time). Returns 0 when saved, -1 on a failure (see fs_last_error) that left the file as it
 * was, and 1 when the file must be written in place instead.
 */
static int save_by_replacing(const wchar_t *wide_path, const char *path, const char *data, size_t length)
{
    DWORD attributes = GetFileAttributesW(wide_path);
    bool exists = attributes != INVALID_FILE_ATTRIBUTES;
    if (exists && (attributes & (FILE_ATTRIBUTE_REPARSE_POINT | FILE_ATTRIBUTE_DIRECTORY)) != 0)
        return 1; /* A link stays a link: written through, in place. */
    if (exists && is_read_only(wide_path))
    {
        /* Replacing it only needs permission to change the folder, so it would work, against the file's own permissions. */
        snprintf(last_error, sizeof(last_error), "%s", error_reason_of_windows(ERROR_ACCESS_DENIED).text); /* as Windows says */
        return -1;
    }
    if (exists && has_several_names(wide_path))
        return 1;
    char name[64];
    snprintf(name, sizeof(name), ".blite-%lu-%lu", (unsigned long)GetCurrentProcessId(), (unsigned long)GetTickCount());
    StringBuilder temporary;
    sb_init(&temporary);
    sb_append(&temporary, path);
    sb_append(&temporary, name);
    wchar_t *wide_temporary = windows_path_for_api(sb_text(&temporary));
    HANDLE file = CreateFileW(wide_temporary, GENERIC_WRITE, 0, NULL, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, NULL);
    int result = 0;
    bool keeps_temporary = false; /* the only copy of the new text */
    if (file == INVALID_HANDLE_VALUE)
    {
        result = 1; /* The folder takes no new files. */
    }
    else
    {
        bool failed = write_handle(file, data, length) != 0;
        if (failed)
            remember_windows_error(GetLastError());
        if (!CloseHandle(file) && !failed) /* the text may not all be on the disk: the save failed */
        {
            remember_windows_error(GetLastError());
            failed = true;
        }
        if (failed)
        {
            result = -1;
        }
        else if (exists ? ReplaceFileW(wide_path, wide_temporary, NULL, REPLACEFILE_IGNORE_MERGE_ERRORS, NULL, NULL)
                 : MoveFileExW(wide_temporary, wide_path, MOVEFILE_WRITE_THROUGH))
        {
            /* ReplaceFileW keeps the attributes on Windows, but not everywhere (Wine doesn't): set them again if they changed. */
            DWORD kept = FILE_ATTRIBUTE_HIDDEN | FILE_ATTRIBUTE_SYSTEM | FILE_ATTRIBUTE_ARCHIVE |
                         FILE_ATTRIBUTE_NOT_CONTENT_INDEXED;
            DWORD now = exists ? GetFileAttributesW(wide_path) : INVALID_FILE_ATTRIBUTES;
            if (exists && now == INVALID_FILE_ATTRIBUTES)
                SYSTEM_ERROR_WINDOWS("GetFileAttributesW", path);
            else if (exists && (now & kept) != (attributes & kept) &&
                     !SetFileAttributesW(wide_path, (now & ~kept) | (attributes & kept)))
                SYSTEM_ERROR_WINDOWS("SetFileAttributesW", path);
        }
        else
        {
            DWORD error = GetLastError();
            if (error == ERROR_UNABLE_TO_MOVE_REPLACEMENT || error == ERROR_UNABLE_TO_MOVE_REPLACEMENT_2)
            {
                /* The old file was moved away, but the new one could not take its name: try once more, else say where it is. */
                if (!MoveFileExW(wide_temporary, wide_path, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
                {
                    ErrorReason reason = error_reason_of_last_windows_error();
                    snprintf(last_error, sizeof(last_error), "cannot replace %s (%s); the new text is in %s", path, reason.text,
                             sb_text(&temporary));
                    result = -1;
                    keeps_temporary = true;
                }
            }
            else
            {
                result = 1; /* for example a network share that can't replace files: in place */
            }
        }
        if (result != 0 && !keeps_temporary && !DeleteFileW(wide_temporary))
            SYSTEM_ERROR_WINDOWS("DeleteFileW", sb_text(&temporary));
    }
    free(wide_temporary);
    sb_free(&temporary);
    return result;
}

int fs_save_file(const char *path, const char *data, size_t length)
{
    wchar_t *wide_path = windows_path_for_api(path);
    int result = save_by_replacing(wide_path, path, data, length);
    if (result == 1)
        result = save_in_place(wide_path, data, length);
    free(wide_path);
    return result;
}

/*
 * A path without the \\?\ prefix that turns off Windows' own handling of paths (File Explorer hands a long one over so):
 * \\?\C:\... becomes C:\..., and \\?\UNC\server\share\... \\server\share\... (malloc'd). Blite's manifest makes long paths work
 * without it, and with it "." and ".." would stay as they are, and one file could have two names. Other paths are returned as they
 * are.
 */
static char *without_long_path_prefix(const char *path)
{
    if (strncmp(path, "\\\\?\\", 4) != 0)
        return mem_strdup(path);
    const char *rest = path + 4;
    if (_strnicmp(rest, "UNC\\", 4) == 0)
    {
        StringBuilder share;
        sb_init(&share);
        sb_append(&share, "\\\\");
        sb_append(&share, rest + 4);
        return sb_take(&share);
    }
    bool has_drive = ((rest[0] >= 'A' && rest[0] <= 'Z') || (rest[0] >= 'a' && rest[0] <= 'z')) && rest[1] == ':';
    return mem_strdup(has_drive ? rest : path); /* a volume's GUID path (\\?\Volume{...}) keeps the prefix it needs */
}

/* `full` (a full path) with the long names of its files and folders (malloc'd), or NULL if it names nothing that exists. */
static char *with_long_names(const char *full)
{
    wchar_t *wide = windows_path_for_api(full); /* GetLongPathNameW takes a long path only in the \\?\ form */
    wchar_t *buffer = mem_alloc(sizeof(wchar_t) * 32768);
    DWORD length = GetLongPathNameW(wide, buffer, 32768);
    free(wide);
    char *result = NULL;
    if (length > 0 && length < 32768)
    {
        char *long_names = wide_text_to_utf8(buffer);
        result = without_long_path_prefix(long_names);
        free(long_names);
    }
    free(buffer);
    return result;
}

/*
 * `full` with the long names of its parts where it has short ones (NTFS's 8.3 names, such as FOLDER~1, which File Explorer hands
 * over for a deep file), so that a file has one name in Blite; malloc'd. A file that doesn't exist yet keeps its name, and gets
 * its folder's long names. Only a path with a ~ can have short names, so no other needs the disk.
 */
static char *without_short_names(const char *full)
{
    if (strchr(full, '~') == NULL)
        return mem_strdup(full);
    char *result = with_long_names(full);
    if (result != NULL)
        return result;
    char *folder = fs_directory_name(full);
    char *long_folder = folder[0] != '\0' && strcmp(folder, full) != 0 ? with_long_names(folder) : NULL;
    result = long_folder != NULL ? fs_join(long_folder, fs_file_name(full)) : mem_strdup(full);
    free(long_folder);
    free(folder);
    return result;
}

char *fs_full_path(const char *path)
{
    char *plain = without_long_path_prefix(path);
    wchar_t *wide_path = wide_text_from_utf8(plain);
    free(plain);
    wchar_t *buffer = mem_alloc(sizeof(wchar_t) * 32768);
    DWORD length = GetFullPathNameW(wide_path, 32768, buffer, NULL);
    free(wide_path);
    char *result = NULL;
    if (length == 0 || length >= 32768)
    {
        result = mem_strdup(path);
    }
    else
    {
        char *full = wide_text_to_utf8(buffer);
        result = without_short_names(full);
        free(full);
    }
    free(buffer);
    return result;
}

char *fs_current_directory(void)
{
    wchar_t buffer[32768];
    DWORD length = GetCurrentDirectoryW(32768, buffer);
    if (length == 0 || length >= 32768)
        return mem_strdup(".");
    char *folder = wide_text_to_utf8(buffer);
    char *plain = without_long_path_prefix(folder); /* as a program that started Blite may have given it */
    free(folder);
    return plain;
}

char *fs_executable_directory(void)
{
    wchar_t buffer[32768];
    DWORD length = GetModuleFileNameW(NULL, buffer, 32768);
    if (length == 0 || length >= 32768)
        return mem_strdup(".");
    char *path = wide_text_to_utf8(buffer);
    char *folder = fs_directory_name(path);
    free(path);
    return folder;
}

bool fs_list_directory(const char *path, bool folders, StringList *names)
{
    char *pattern = fs_join(path, "*");
    wchar_t *wide_pattern = windows_path_for_api(pattern);
    free(pattern);
    WIN32_FIND_DATAW data;
    HANDLE handle = FindFirstFileW(wide_pattern, &data);
    free(wide_pattern);
    if (handle == INVALID_HANDLE_VALUE)
        return false;
    do
    {
        if (wcscmp(data.cFileName, L".") == 0 || wcscmp(data.cFileName, L"..") == 0)
            continue;
        bool is_folder = (data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
        if (is_folder == folders)
            strlist_add_owned(names, wide_text_to_utf8(data.cFileName));
    }
    while (FindNextFileW(handle, &data));
    bool is_complete = GetLastError() == ERROR_NO_MORE_FILES;
    if (!is_complete)
        SYSTEM_ERROR_WINDOWS("FindNextFileW", path);
    if (!FindClose(handle))
        SYSTEM_ERROR_WINDOWS("FindClose", path);
    return is_complete;
}

bool fs_is_rooted(const char *path)
{
    if (fs_is_separator(path[0]))
        return true;
    return path[0] != '\0' && path[1] == ':';
}

#else

static FILE *open_file(const char *path, const char *mode)
{
    return fopen(path, mode);
}

bool fs_file_exists(const char *path)
{
    struct stat info;
    return stat(path, &info) == 0 && !S_ISDIR(info.st_mode);
}

bool fs_is_read_only(const char *path)
{
    return access(path, W_OK) != 0 && (errno == EACCES || errno == EPERM || errno == EROFS);
}

bool fs_directory_exists(const char *path)
{
    struct stat info;
    return stat(path, &info) == 0 && S_ISDIR(info.st_mode);
}

FileStamp fs_file_stamp(const char *path)
{
    FileStamp stamp = { false, 0, 0 };
    struct stat info;
    if (stat(path, &info) == 0 && !S_ISDIR(info.st_mode))
    {
        stamp.exists = true;
        stamp.modified = (long long)info.st_mtim.tv_sec * 1000000000LL + info.st_mtim.tv_nsec;
        stamp.size = (long long)info.st_size;
    }
    return stamp;
}

/* Writes all of `data` to an open file, going on after a short write or a signal; returns 0 or an errno code. */
static int write_descriptor(int descriptor, const char *data, size_t length)
{
    while (length > 0)
    {
        ssize_t written = write(descriptor, data, length);
        if (written < 0)
        {
            if (errno == EINTR)
                continue;
            return errno;
        }
        data += written;
        length -= (size_t)written;
    }
    return 0;
}

/* Writes the file over its old contents, following a link, and flushes it to the disk; returns 0 or -1 (see fs_last_error). */
static int save_in_place(const char *path, const char *data, size_t length)
{
    int descriptor = open(path, O_WRONLY | O_CREAT | O_TRUNC, 0666);
    if (descriptor < 0)
    {
        remember_error(errno);
        return -1;
    }
    int code = write_descriptor(descriptor, data, length);
    if (code == 0 && fsync(descriptor) != 0)
        code = errno;
    if (close(descriptor) != 0 && code == 0)
        code = errno;
    if (code != 0)
    {
        remember_error(code);
        return -1;
    }
    return 0;
}

/* Gives the new file the old one's owner and permissions (in that order: a new owner clears set-user-ID); 0 if it could. */
static int copy_owner_and_permissions(int descriptor, const struct stat *old)
{
    struct stat created;
    if (fstat(descriptor, &created) != 0)
        return -1;
    if ((created.st_uid != old->st_uid || created.st_gid != old->st_gid) && fchown(descriptor, old->st_uid, old->st_gid) != 0)
        return -1;
    return fchmod(descriptor, old->st_mode & 07777);
}

/* Copies the extended attributes (ACLs, SELinux labels, user attributes) of `path` to the new file; 0 if all of them could be. */
static int copy_extended_attributes(const char *path, int descriptor)
{
#ifdef __linux__
    ssize_t size = listxattr(path, NULL, 0);
    if (size < 0)
        return errno == ENOTSUP ? 0 : -1;
    if (size == 0)
        return 0;
    char *names = mem_alloc((size_t)size);
    size = listxattr(path, names, (size_t)size);
    int result = size < 0 ? -1 : 0;
    for (ssize_t at = 0; result == 0 && at < size; at += (ssize_t)strlen(names + at) + 1)
    {
        const char *name = names + at;
        ssize_t value_size = getxattr(path, name, NULL, 0);
        char *value = mem_alloc(value_size > 0 ? (size_t)value_size : 1);
        value_size = value_size < 0 ? -1 : getxattr(path, name, value, value_size > 0 ? (size_t)value_size : 0);
        if (value_size < 0 || fsetxattr(descriptor, name, value, (size_t)value_size, 0) != 0)
            result = -1;
        free(value);
    }
    free(names);
    return result;
#else
    (void)path;
    (void)descriptor;
    return 0;
#endif
}

/*
 * Flushes a folder's list of files to the disk, so that a rename in it survives a power cut. The file is saved either way, so a
 * failure is reported, not returned. Not failures: a folder that the user may write but not read (EACCES), which nobody can open
 * to flush, and a file system that can't flush folders (EINVAL, ENOTSUP).
 */
static void flush_folder(const char *folder)
{
    int descriptor = open(folder, O_RDONLY);
    if (descriptor < 0)
    {
        if (errno != EACCES)
            SYSTEM_ERROR("open", errno, folder);
        return;
    }
    if (fsync(descriptor) != 0 && errno != EINVAL && errno != ENOTSUP)
        SYSTEM_ERROR("fsync", errno, folder);
    if (close(descriptor) != 0)
        SYSTEM_ERROR("close", errno, folder);
}

/* The permissions of a new file: 0666 less the umask, which can only be read by setting it. */
static mode_t new_file_permissions(void)
{
    mode_t mask = umask(0);
    umask(mask);
    return 0666 & ~mask;
}

/*
 * Writes the new file next to `target` and renames it over it. Returns 0 when saved, -1 on a failure (see fs_last_error) that left
 * the file as it was, and 1 when the file must be written in place instead.
 */
static int save_by_replacing(const char *target, const char *data, size_t length)
{
    struct stat old;
    bool exists = stat(target, &old) == 0;
    if (exists && (!S_ISREG(old.st_mode) || old.st_nlink > 1))
        return 1; /* A device, or a file with several names: replacing would leave the other names with the old contents. */
    if (exists && access(target, W_OK) != 0)
    {
        remember_error(errno); /* Writing in place would fail too: the folder's permissions must not let it through. */
        return -1;
    }
    char *folder = fs_directory_name(target);
    if (folder[0] == '\0')
    {
        /* A name without a folder ("notes.txt", as typed at a prompt) is in the current one, not in "/". */
        free(folder);
        folder = mem_strdup(".");
    }
    StringBuilder temporary;
    sb_init(&temporary);
    sb_append(&temporary, folder);
    sb_append(&temporary, "/.");
    sb_append(&temporary, fs_file_name(target));
    sb_append(&temporary, ".blite-XXXXXX");
    int descriptor = mkstemp(temporary.data);
    if (descriptor < 0)
    {
        sb_free(&temporary);
        free(folder);
        return 1; /* The folder takes no new files. */
    }
    bool keeps_all = exists ? copy_owner_and_permissions(descriptor, &old) == 0 &&
                     copy_extended_attributes(target, descriptor) == 0
                     : fchmod(descriptor, new_file_permissions()) == 0;
    int code = keeps_all ? write_descriptor(descriptor, data, length) : 0;
    if (keeps_all && code == 0 && fsync(descriptor) != 0)
        code = errno;
    if (close(descriptor) != 0)
    {
        if (code == 0)
            code = errno;
        else
            SYSTEM_ERROR("close", errno, temporary.data); /* after an earlier failure, which is the one returned */
    }
    int result = !keeps_all ? 1 : 0;
    if (keeps_all && code == 0 && rename(temporary.data, target) != 0)
        code = errno;
    if (!keeps_all || code != 0)
    {
        if (unlink(temporary.data) != 0)
            SYSTEM_ERROR("unlink", errno, temporary.data);
        if (code != 0)
        {
            remember_error(code);
            result = -1;
        }
    }
    else
    {
        flush_folder(folder);
    }
    sb_free(&temporary);
    free(folder);
    return result;
}

int fs_save_file(const char *path, const char *data, size_t length)
{
    /* A link stays a link: the file it leads to is replaced. A link that leads nowhere is written through, creating its file. */
    struct stat link;
    char *target = NULL;
    if (lstat(path, &link) == 0 && S_ISLNK(link.st_mode))
    {
        target = realpath(path, NULL);
        if (target == NULL)
            return save_in_place(path, data, length);
    }
    int result = save_by_replacing(target != NULL ? target : path, data, length);
    if (result == 1)
        result = save_in_place(target != NULL ? target : path, data, length);
    free(target);
    return result;
}

/* Removes "." and resolves ".." in an absolute path. */
static char *normalize(const char *path)
{
    StringList parts;
    strlist_init(&parts);
    const char *start = path;
    while (*start != '\0')
    {
        while (*start == '/')
            start++;
        const char *end = start;
        while (*end != '\0' && *end != '/')
            end++;
        size_t length = (size_t)(end - start);
        if (length == 0 || (length == 1 && start[0] == '.'))
        {
            /* skip */
        }
        else if (length == 2 && start[0] == '.' && start[1] == '.')
        {
            if (parts.length > 0)
                strlist_remove_at(&parts, parts.length - 1);
        }
        else
        {
            strlist_add_owned(&parts, mem_strndup(start, length));
        }
        start = end;
    }
    StringBuilder result;
    sb_init(&result);
    for (int i = 0; i < parts.length; i++)
    {
        sb_append_char(&result, '/');
        sb_append(&result, parts.data[i]);
    }
    if (parts.length == 0)
        sb_append_char(&result, '/');
    strlist_free(&parts);
    return sb_take(&result);
}

char *fs_full_path(const char *path)
{
    if (path[0] == '/')
        return normalize(path);
    char *current = fs_current_directory();
    char *joined = fs_join(current, path);
    char *result = normalize(joined);
    free(current);
    free(joined);
    return result;
}

char *fs_current_directory(void)
{
    size_t size = 256;
    for (;;)
    {
        char *buffer = mem_alloc(size);
        if (getcwd(buffer, size) != NULL)
            return buffer;
        free(buffer);
        if (errno != ERANGE)
            return mem_strdup(".");
        size *= 2;
    }
}

char *fs_executable_directory(void)
{
    char buffer[4096];
    ssize_t length = readlink("/proc/self/exe", buffer, sizeof(buffer) - 1);
    if (length <= 0)
        return mem_strdup(".");
    buffer[length] = '\0';
    return fs_directory_name(buffer);
}

bool fs_list_directory(const char *path, bool folders, StringList *names)
{
    DIR *directory = opendir(path);
    if (directory == NULL)
        return false;
    struct dirent *entry;
    while ((entry = readdir(directory)) != NULL)
    {
        if (strcmp(entry->d_name, ".") == 0 || strcmp(entry->d_name, "..") == 0)
            continue;
        char *full = fs_join(path, entry->d_name);
        bool is_folder = fs_directory_exists(full);
        free(full);
        if (is_folder == folders)
            strlist_add(names, entry->d_name);
    }
    closedir(directory);
    return true;
}

bool fs_is_rooted(const char *path)
{
    return path[0] == '/';
}

#endif

int fs_create_private_folder(const char *path)
{
    if (path[0] == '\0' || fs_directory_exists(path))
        return 0;
    char *parent = fs_directory_name(path);
    bool parent_ok = strcmp(parent, path) == 0 || parent[0] == '\0' || fs_create_private_folder(parent) == 0;
    free(parent);
    if (!parent_ok)
        return -1;
#ifdef _WIN32
    wchar_t *wide_path = windows_path_for_api(path);
    DWORD error = CreateDirectoryW(wide_path, NULL) ? NO_ERROR : GetLastError(); /* before free, which may change it */
    free(wide_path);
    if (error != NO_ERROR && error != ERROR_ALREADY_EXISTS)
    {
        remember_windows_error(error);
        return -1;
    }
    return 0;
#else
    if (mkdir(path, 0700) != 0 && errno != EEXIST)
    {
        remember_error(errno);
        return -1;
    }
    return 0;
#endif
}

int fs_change_directory(const char *path)
{
#ifdef _WIN32
    /*
     * Not the \\?\ form of windows_path_for_api: Windows allows a current folder of MAX_PATH or more only to a long-path-aware
     * program, which takes it as it is, and with the prefix the current folder would keep it (and look like a share's).
     */
    wchar_t *wide_path = wide_text_from_utf8(path);
    DWORD error = SetCurrentDirectoryW(wide_path) ? NO_ERROR : GetLastError(); /* before free, which may change it */
    free(wide_path);
    if (error != NO_ERROR)
    {
        remember_windows_error(error);
        return -1;
    }
    return 0;
#else
    if (chdir(path) != 0)
    {
        remember_error(errno);
        return -1;
    }
    return 0;
#endif
}

/* Deletes a file; returns 0, or -1 (see fs_last_error). A file that doesn't exist counts as deleted if `missing_is_deleted`. */
static int delete_file(const char *path, bool missing_is_deleted)
{
#ifdef _WIN32
    wchar_t *wide_path = windows_path_for_api(path);
    DWORD error = DeleteFileW(wide_path) ? NO_ERROR : GetLastError(); /* before free, which may change it */
    free(wide_path);
    if (error != NO_ERROR && !(missing_is_deleted && error == ERROR_FILE_NOT_FOUND))
    {
        remember_windows_error(error);
        return -1;
    }
    return 0;
#else
    if (unlink(path) != 0 && !(missing_is_deleted && errno == ENOENT))
    {
        remember_error(errno);
        return -1;
    }
    return 0;
#endif
}

int fs_delete_file(const char *path)
{
    return delete_file(path, false);
}

int fs_delete_file_if_present(const char *path)
{
    return delete_file(path, true);
}

char *fs_fixed_path(const char *path)
{
#ifdef _WIN32
    return fs_full_path(path);
#else
    if (fs_is_rooted(path))
        return mem_strdup(path);
    char *folder = fs_current_directory();
    char *fixed = fs_join(folder, path);
    free(folder);
    return fixed;
#endif
}

bool fs_same_stamp(const FileStamp *a, const FileStamp *b)
{
    return a->exists == b->exists && a->modified == b->modified && a->size == b->size;
}

char *fs_read_all(const char *path, size_t *length)
{
    FILE *file = open_file(path, "rb");
    if (file == NULL)
    {
        remember_error(errno);
        return NULL;
    }
    StringBuilder data;
    sb_init(&data);
    char buffer[65536];
    size_t count;
    while ((count = fread(buffer, 1, sizeof(buffer), file)) > 0)
        sb_append_n(&data, buffer, count);
    bool failed = ferror(file) != 0;
    /* A failure to close after a complete read leaves the text as read: it is kept, and the failure reported (Mikael's choice). */
    if (fclose(file) != 0)
        SYSTEM_ERROR("fclose", errno, path);
    if (failed)
    {
        remember_error(EIO);
        sb_free(&data);
        return NULL;
    }
    *length = data.length;
    return sb_take(&data);
}

int fs_write_all(const char *path, const char *data, size_t length)
{
    FILE *file = open_file(path, "wb");
    if (file == NULL)
    {
        remember_error(errno);
        return errno != 0 ? errno : -1;
    }
    size_t written = length > 0 ? fwrite(data, 1, length, file) : 0;
    bool failed = written != length;
    if (fclose(file) != 0)
        failed = true;
    if (failed)
    {
        remember_error(errno != 0 ? errno : EIO);
        return -1;
    }
    return 0;
}

int fs_copy_file(const char *from, const char *to)
{
    size_t length;
    char *data = fs_read_all(from, &length);
    if (data == NULL)
        return -1;
    /* Saved as a file is: a failure (a full disk) leaves no half copy, and an earlier copy stays whole until this one is done. */
    int result = fs_save_file(to, data, length);
    free(data);
#ifndef _WIN32
    if (result == 0)
    {
        /* The copy has the text; if it can't get the original's permissions, that is reported, but the copy is kept. */
        struct stat info;
        if (stat(from, &info) != 0)
            SYSTEM_ERROR("stat", errno, from);
        else if (chmod(to, info.st_mode & 07777) != 0)
            SYSTEM_ERROR("chmod", errno, to);
    }
#endif
    return result;
}

char *fs_join(const char *folder, const char *name)
{
    StringBuilder result;
    sb_init(&result);
    sb_append(&result, folder);
    size_t length = strlen(folder);
    if (length > 0 && !fs_is_separator(folder[length - 1]))
        sb_append_char(&result, fs_separator());
    sb_append(&result, name);
    return sb_take(&result);
}

const char *fs_file_name(const char *path)
{
    const char *name = path;
    for (const char *p = path; *p != '\0'; p++)
    {
        if (fs_is_separator(*p) || (fs_separator() == '\\' && *p == ':'))
            name = p + 1;
    }
    return name;
}

char *fs_directory_name(const char *path)
{
    const char *name = fs_file_name(path);
    size_t length = (size_t)(name - path);
    while (length > 1 && fs_is_separator(path[length - 1]))
        length--;
    if (length == 1 && fs_is_separator(path[0]))
        return mem_strdup(fs_separator() == '/' ? "/" : "\\");
    return mem_strndup(path, length);
}

char *fs_folder_of(const char *path)
{
    char *folder = fs_directory_name(path);
    size_t length = strlen(folder);
    if (length == 0 || folder[length - 1] != ':' || fs_separator() != '\\')
        return folder;
    /* "C:" alone means the current folder of that drive. */
    char *root = fs_join(folder, "");
    free(folder);
    return root;
}

char *fs_link_target(const char *path)
{
#ifdef _WIN32
    (void)path;
    return NULL;
#else
    char *target = realpath(path, NULL);
    if (target == NULL || strcmp(target, path) == 0)
    {
        free(target);
        return NULL;
    }
    return target;
#endif
}

static bool same_part(const char *a, size_t a_length, const char *b, size_t b_length)
{
    if (a_length != b_length)
        return false;
    for (size_t i = 0; i < a_length; i++)
    {
        char x = a[i];
        char y = b[i];
        if (fs_ignores_case())
        {
            if (x >= 'A' && x <= 'Z')
                x = (char)(x + 32);
            if (y >= 'A' && y <= 'Z')
                y = (char)(y + 32);
        }
        if (x != y)
            return false;
    }
    return true;
}

/* Splits a path into its parts (start offsets and lengths). */
static int split_parts(const char *path, int *starts, int *lengths, int capacity)
{
    int count = 0;
    int i = 0;
    while (path[i] != '\0' && count < capacity)
    {
        while (fs_is_separator(path[i]))
            i++;
        if (path[i] == '\0')
            break;
        int start = i;
        while (path[i] != '\0' && !fs_is_separator(path[i]))
            i++;
        starts[count] = start;
        lengths[count] = i - start;
        count++;
    }
    return count;
}

/* Finds the next part of a path at *cursor, skipping separators; returns false at the end of the path. */
static bool next_part(const char **cursor, const char **start, size_t *length)
{
    const char *p = *cursor;
    while (fs_is_separator(*p))
        p++;
    if (*p == '\0')
    {
        *cursor = p;
        return false;
    }
    *start = p;
    while (*p != '\0' && !fs_is_separator(*p))
        p++;
    *length = (size_t)(p - *start);
    *cursor = p;
    return true;
}

bool fs_is_inside(const char *folder, const char *path)
{
    if (!fs_is_rooted(folder) || !fs_is_rooted(path))
        return false;
    const char *folder_cursor = folder;
    const char *path_cursor = path;
    const char *folder_part;
    const char *path_part;
    size_t folder_length;
    size_t path_length;
    while (next_part(&folder_cursor, &folder_part, &folder_length))
    {
        if (!next_part(&path_cursor, &path_part, &path_length) ||
            !same_part(folder_part, folder_length, path_part, path_length))
            return false;
    }
    return next_part(&path_cursor, &path_part, &path_length);
}

/* True for a folder with nothing above it: "/" or "\\", and on Windows "C:" or a share "\\\\server\\share". */
static bool is_root_folder(const char *folder, size_t length)
{
    if (length == 0 || (length == 1 && fs_is_separator(folder[0])))
        return true;
    if (fs_separator() != '\\')
        return false;
    if (length == 2 && folder[1] == ':')
        return true;
    if (length > 2 && fs_is_separator(folder[0]) && fs_is_separator(folder[1]))
    {
        enum { SHARE_PARTS = 2 };
        int starts[SHARE_PARTS + 1];
        int lengths[SHARE_PARTS + 1];
        char *copy = mem_strndup(folder, length);
        int parts = split_parts(copy, starts, lengths, SHARE_PARTS + 1);
        free(copy);
        return parts <= SHARE_PARTS;
    }
    return false;
}

/* The length of `folder` without the separators at its end; a separator alone stays. */
static size_t length_without_last_separators(const char *folder)
{
    size_t length = strlen(folder);
    while (length > 1 && fs_is_separator(folder[length - 1]))
        length--;
    return length;
}

bool fs_is_root(const char *folder)
{
    return folder[0] != '\0' && is_root_folder(folder, length_without_last_separators(folder));
}

char *fs_parent_folder(const char *folder)
{
    size_t length = length_without_last_separators(folder);
    if (is_root_folder(folder, length))
        return NULL;
    char *trimmed = mem_strndup(folder, length);
    char *parent = fs_directory_name(trimmed);
    free(trimmed);
    if (parent[0] == '\0')
    {
        free(parent);
        return NULL; /* a relative name with no folder in it */
    }
    if (fs_separator() == '\\' && strlen(parent) == 2 && parent[1] == ':')
    {
        char *drive_top = fs_join(parent, "");
        free(parent);
        return drive_top;
    }
    return parent;
}

char *fs_relative_path(const char *folder, const char *path)
{
    enum { MAX_PARTS = 256 };
    int folder_starts[MAX_PARTS];
    int folder_lengths[MAX_PARTS];
    int path_starts[MAX_PARTS];
    int path_lengths[MAX_PARTS];
    int folder_count = split_parts(folder, folder_starts, folder_lengths, MAX_PARTS);
    int path_count = split_parts(path, path_starts, path_lengths, MAX_PARTS);
    int common = 0;
    while (common < folder_count && common < path_count &&
           same_part(folder + folder_starts[common], (size_t)folder_lengths[common],
                     path + path_starts[common], (size_t)path_lengths[common]))
        common++;
    if (common == 0 && fs_separator() == '\\')
        return mem_strdup(path); /* different drives */
    StringBuilder result;
    sb_init(&result);
    for (int i = common; i < folder_count; i++)
    {
        if (result.length > 0)
            sb_append_char(&result, fs_separator());
        sb_append(&result, "..");
    }
    for (int i = common; i < path_count; i++)
    {
        if (result.length > 0)
            sb_append_char(&result, fs_separator());
        sb_append_n(&result, path + path_starts[i], (size_t)path_lengths[i]);
    }
    if (result.length == 0)
        sb_append_char(&result, '.');
    return sb_take(&result);
}
