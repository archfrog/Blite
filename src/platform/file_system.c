#include "file_system.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "foundation/memory.h"
#include "foundation/string_builder.h"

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

static char last_error[256] = "";

static void remember_error(int code)
{
    snprintf(last_error, sizeof(last_error), "%s", strerror(code));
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

int fs_is_separator(char c)
{
#ifdef _WIN32
    return c == '\\' || c == '/';
#else
    return c == '/';
#endif
}

int fs_ignores_case(void)
{
#ifdef _WIN32
    return 1;
#else
    return 0;
#endif
}

#ifdef _WIN32

/* UTF-8 to a malloc'd UTF-16 string. */
static wchar_t *wide(const char *text)
{
    int length = MultiByteToWideChar(CP_UTF8, 0, text, -1, NULL, 0);
    wchar_t *result = mem_alloc(sizeof(wchar_t) * (size_t)(length > 0 ? length : 1));
    if (length <= 0)
    {
        result[0] = 0;
        return result;
    }
    MultiByteToWideChar(CP_UTF8, 0, text, -1, result, length);
    return result;
}

/* UTF-16 to a malloc'd UTF-8 string. */
static char *narrow(const wchar_t *text)
{
    int length = WideCharToMultiByte(CP_UTF8, 0, text, -1, NULL, 0, NULL, NULL);
    char *result = mem_alloc((size_t)(length > 0 ? length : 1));
    if (length <= 0)
    {
        result[0] = 0;
        return result;
    }
    WideCharToMultiByte(CP_UTF8, 0, text, -1, result, length, NULL, NULL);
    return result;
}

static FILE *open_file(const char *path, const char *mode)
{
    wchar_t *wide_path = wide(path);
    wchar_t *wide_mode = wide(mode);
    FILE *file = _wfopen(wide_path, wide_mode);
    free(wide_path);
    free(wide_mode);
    return file;
}

int fs_file_exists(const char *path)
{
    wchar_t *wide_path = wide(path);
    DWORD attributes = GetFileAttributesW(wide_path);
    free(wide_path);
    return attributes != INVALID_FILE_ATTRIBUTES && (attributes & FILE_ATTRIBUTE_DIRECTORY) == 0;
}

/*
 * True for a file the user may not write: one with the read-only attribute, or one whose permissions deny it, which only opening
 * it for writing tells (Samba, for one, does not set the attribute). A file in use by another program is not read-only.
 */
static int is_read_only(const wchar_t *wide_path)
{
    DWORD attributes = GetFileAttributesW(wide_path);
    if (attributes == INVALID_FILE_ATTRIBUTES || (attributes & FILE_ATTRIBUTE_DIRECTORY) != 0)
    {
        return 0;
    }
    if ((attributes & FILE_ATTRIBUTE_READONLY) != 0)
    {
        return 1;
    }
    HANDLE file = CreateFileW(wide_path, FILE_WRITE_DATA, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL,
                              OPEN_EXISTING, 0, NULL);
    if (file == INVALID_HANDLE_VALUE)
    {
        DWORD error = GetLastError();
        return error == ERROR_ACCESS_DENIED || error == ERROR_WRITE_PROTECT;
    }
    CloseHandle(file);
    return 0;
}

int fs_is_read_only(const char *path)
{
    wchar_t *wide_path = wide(path);
    int read_only = is_read_only(wide_path);
    free(wide_path);
    return read_only;
}

int fs_directory_exists(const char *path)
{
    wchar_t *wide_path = wide(path);
    DWORD attributes = GetFileAttributesW(wide_path);
    free(wide_path);
    return attributes != INVALID_FILE_ATTRIBUTES && (attributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
}

FileStamp fs_file_stamp(const char *path)
{
    FileStamp stamp = { 0, 0, 0 };
    WIN32_FILE_ATTRIBUTE_DATA data;
    wchar_t *wide_path = wide(path);
    BOOL found = GetFileAttributesExW(wide_path, GetFileExInfoStandard, &data);
    free(wide_path);
    if (found && (data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) == 0)
    {
        stamp.exists = 1;
        stamp.modified = ((long long)data.ftLastWriteTime.dwHighDateTime << 32) | data.ftLastWriteTime.dwLowDateTime;
        stamp.size = ((long long)data.nFileSizeHigh << 32) | data.nFileSizeLow;
    }
    return stamp;
}

int fs_copy_file(const char *from, const char *to)
{
    wchar_t *wide_from = wide(from);
    wchar_t *wide_to = wide(to);
    BOOL ok = CopyFileW(wide_from, wide_to, FALSE);
    free(wide_from);
    free(wide_to);
    if (!ok)
    {
        snprintf(last_error, sizeof(last_error), "cannot copy (error %lu)", (unsigned long)GetLastError());
        return -1;
    }
    return 0;
}

static void remember_windows_error(const char *what, const char *path)
{
    snprintf(last_error, sizeof(last_error), "cannot %s %s (error %lu)", what, path, (unsigned long)GetLastError());
}

/* Writes all of `data` to an open file and flushes it to the disk; returns 0, or -1 with GetLastError set. */
static int write_handle(HANDLE file, const char *data, size_t length)
{
    while (length > 0)
    {
        DWORD chunk = length > 0x40000000 ? 0x40000000 : (DWORD)length;
        DWORD written = 0;
        if (!WriteFile(file, data, chunk, &written, NULL))
        {
            return -1;
        }
        data += written;
        length -= written;
    }
    return FlushFileBuffers(file) ? 0 : -1;
}

/* Writes the file over its old contents, keeping its attributes, and flushes it to the disk; returns 0 or -1. */
static int save_in_place(const wchar_t *wide_path, const char *path, const char *data, size_t length)
{
    HANDLE file = CreateFileW(wide_path, GENERIC_WRITE, 0, NULL, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (file == INVALID_HANDLE_VALUE)
    {
        remember_windows_error("write", path);
        return -1;
    }
    int failed = !SetEndOfFile(file) || write_handle(file, data, length) != 0;
    if (failed)
    {
        remember_windows_error("write", path);
    }
    CloseHandle(file);
    return failed ? -1 : 0;
}

/*
 * True if the file has more than one name (hard links): replacing it would leave the other names with the old contents. On a
 * network share, Windows can say that there is one name when there are more (seen with Samba 4.25).
 */
static int has_several_names(const wchar_t *wide_path)
{
    HANDLE file = CreateFileW(wide_path, 0, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL, OPEN_EXISTING, 0, NULL);
    if (file == INVALID_HANDLE_VALUE)
    {
        return 0;
    }
    BY_HANDLE_FILE_INFORMATION information;
    int several = GetFileInformationByHandle(file, &information) && information.nNumberOfLinks > 1;
    CloseHandle(file);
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
    int exists = attributes != INVALID_FILE_ATTRIBUTES;
    if (exists && (attributes & (FILE_ATTRIBUTE_REPARSE_POINT | FILE_ATTRIBUTE_DIRECTORY)) != 0)
    {
        return 1; /* a link stays a link: written through, in place */
    }
    if (exists && is_read_only(wide_path))
    {
        /* Replacing it only needs permission to change the folder, so it would work, against the file's own permissions. */
        snprintf(last_error, sizeof(last_error), "cannot write %s: the file is read-only", path);
        return -1;
    }
    if (exists && has_several_names(wide_path))
    {
        return 1;
    }
    char name[64];
    snprintf(name, sizeof(name), ".blite-%lu-%lu", (unsigned long)GetCurrentProcessId(), (unsigned long)GetTickCount());
    StringBuilder temporary;
    sb_init(&temporary);
    sb_append(&temporary, path);
    sb_append(&temporary, name);
    wchar_t *wide_temporary = wide(sb_text(&temporary));
    HANDLE file = CreateFileW(wide_temporary, GENERIC_WRITE, 0, NULL, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, NULL);
    int result = 0;
    int keeps_temporary = 0; /* the only copy of the new text */
    if (file == INVALID_HANDLE_VALUE)
    {
        result = 1; /* the folder takes no new files */
    }
    else
    {
        int failed = write_handle(file, data, length) != 0;
        if (failed)
        {
            remember_windows_error("write", sb_text(&temporary));
        }
        CloseHandle(file);
        if (failed)
        {
            result = -1;
        }
        else if (exists ? ReplaceFileW(wide_path, wide_temporary, NULL, REPLACEFILE_IGNORE_MERGE_ERRORS, NULL, NULL)
                        : MoveFileExW(wide_temporary, wide_path, MOVEFILE_WRITE_THROUGH))
        {
            /* ReplaceFileW keeps the attributes on Windows, but not everywhere (Wine doesn't): set them again if they changed. */
            DWORD kept = FILE_ATTRIBUTE_HIDDEN | FILE_ATTRIBUTE_SYSTEM | FILE_ATTRIBUTE_ARCHIVE | FILE_ATTRIBUTE_NOT_CONTENT_INDEXED;
            DWORD now = GetFileAttributesW(wide_path);
            if (exists && now != INVALID_FILE_ATTRIBUTES && (now & kept) != (attributes & kept))
            {
                SetFileAttributesW(wide_path, (now & ~kept) | (attributes & kept));
            }
        }
        else
        {
            DWORD error = GetLastError();
            if (error == ERROR_UNABLE_TO_MOVE_REPLACEMENT || error == ERROR_UNABLE_TO_MOVE_REPLACEMENT_2)
            {
                /* The old file was moved away, but the new one could not take its name: try once more, else say where it is. */
                if (!MoveFileExW(wide_temporary, wide_path, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
                {
                    snprintf(last_error, sizeof(last_error), "cannot replace %s; the new text is in %s (error %lu)", path,
                             sb_text(&temporary), (unsigned long)GetLastError());
                    result = -1;
                    keeps_temporary = 1;
                }
            }
            else
            {
                result = 1; /* for example a network share that can't replace files: in place */
            }
        }
        if (result != 0 && !keeps_temporary)
        {
            DeleteFileW(wide_temporary);
        }
    }
    free(wide_temporary);
    sb_free(&temporary);
    return result;
}

int fs_save_file(const char *path, const char *data, size_t length)
{
    wchar_t *wide_path = wide(path);
    int result = save_by_replacing(wide_path, path, data, length);
    if (result == 1)
    {
        result = save_in_place(wide_path, path, data, length);
    }
    free(wide_path);
    return result;
}

char *fs_full_path(const char *path)
{
    wchar_t *wide_path = wide(path);
    wchar_t buffer[32768];
    DWORD length = GetFullPathNameW(wide_path, 32768, buffer, NULL);
    free(wide_path);
    if (length == 0 || length >= 32768)
    {
        return mem_strdup(path);
    }
    return narrow(buffer);
}

char *fs_current_directory(void)
{
    wchar_t buffer[32768];
    DWORD length = GetCurrentDirectoryW(32768, buffer);
    if (length == 0 || length >= 32768)
    {
        return mem_strdup(".");
    }
    return narrow(buffer);
}

char *fs_executable_directory(void)
{
    wchar_t buffer[32768];
    DWORD length = GetModuleFileNameW(NULL, buffer, 32768);
    if (length == 0 || length >= 32768)
    {
        return mem_strdup(".");
    }
    char *path = narrow(buffer);
    char *folder = fs_directory_name(path);
    free(path);
    return folder;
}

int fs_list_directory(const char *path, int folders, StringList *names)
{
    char *pattern = fs_join(path, "*");
    wchar_t *wide_pattern = wide(pattern);
    free(pattern);
    WIN32_FIND_DATAW data;
    HANDLE handle = FindFirstFileW(wide_pattern, &data);
    free(wide_pattern);
    if (handle == INVALID_HANDLE_VALUE)
    {
        return 0;
    }
    do
    {
        if (wcscmp(data.cFileName, L".") == 0 || wcscmp(data.cFileName, L"..") == 0)
        {
            continue;
        }
        int is_folder = (data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
        if (is_folder == (folders != 0))
        {
            strlist_add_owned(names, narrow(data.cFileName));
        }
    }
    while (FindNextFileW(handle, &data));
    FindClose(handle);
    return 1;
}

int fs_is_rooted(const char *path)
{
    if (fs_is_separator(path[0]))
    {
        return 1;
    }
    return path[0] != '\0' && path[1] == ':';
}

#else

static FILE *open_file(const char *path, const char *mode)
{
    return fopen(path, mode);
}

int fs_file_exists(const char *path)
{
    struct stat info;
    return stat(path, &info) == 0 && !S_ISDIR(info.st_mode);
}

int fs_is_read_only(const char *path)
{
    return access(path, W_OK) != 0 && (errno == EACCES || errno == EPERM || errno == EROFS);
}

int fs_directory_exists(const char *path)
{
    struct stat info;
    return stat(path, &info) == 0 && S_ISDIR(info.st_mode);
}

FileStamp fs_file_stamp(const char *path)
{
    FileStamp stamp = { 0, 0, 0 };
    struct stat info;
    if (stat(path, &info) == 0 && !S_ISDIR(info.st_mode))
    {
        stamp.exists = 1;
        stamp.modified = (long long)info.st_mtim.tv_sec * 1000000000LL + info.st_mtim.tv_nsec;
        stamp.size = (long long)info.st_size;
    }
    return stamp;
}

int fs_copy_file(const char *from, const char *to)
{
    size_t length;
    char *data = fs_read_all(from, &length);
    if (data == NULL)
    {
        return -1;
    }
    int result = fs_write_all(to, data, length);
    free(data);
    if (result == 0)
    {
        struct stat info;
        if (stat(from, &info) == 0)
        {
            chmod(to, info.st_mode & 07777);
        }
    }
    return result;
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
            {
                continue;
            }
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
    {
        code = errno;
    }
    if (close(descriptor) != 0 && code == 0)
    {
        code = errno;
    }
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
    {
        return -1;
    }
    if ((created.st_uid != old->st_uid || created.st_gid != old->st_gid) && fchown(descriptor, old->st_uid, old->st_gid) != 0)
    {
        return -1;
    }
    return fchmod(descriptor, old->st_mode & 07777);
}

/* Copies the extended attributes (ACLs, SELinux labels, user attributes) of `path` to the new file; 0 if all of them could be. */
static int copy_extended_attributes(const char *path, int descriptor)
{
#ifdef __linux__
    ssize_t size = listxattr(path, NULL, 0);
    if (size < 0)
    {
        return errno == ENOTSUP ? 0 : -1;
    }
    if (size == 0)
    {
        return 0;
    }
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
        {
            result = -1;
        }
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

/* Flushes a folder's list of files to the disk, so that a rename in it survives a power cut. Failures are harmless: ignored. */
static void flush_folder(const char *folder)
{
    int descriptor = open(folder, O_RDONLY);
    if (descriptor >= 0)
    {
        fsync(descriptor);
        close(descriptor);
    }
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
    int exists = stat(target, &old) == 0;
    if (exists && (!S_ISREG(old.st_mode) || old.st_nlink > 1))
    {
        return 1; /* a device, or a file with several names: replacing would leave the other names with the old contents */
    }
    if (exists && access(target, W_OK) != 0)
    {
        remember_error(errno); /* writing in place would fail too: the folder's permissions must not let it through */
        return -1;
    }
    char *folder = fs_directory_name(target);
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
        return 1; /* the folder takes no new files */
    }
    int keeps_all = exists ? copy_owner_and_permissions(descriptor, &old) == 0 &&
                                 copy_extended_attributes(target, descriptor) == 0
                           : fchmod(descriptor, new_file_permissions()) == 0;
    int code = keeps_all ? write_descriptor(descriptor, data, length) : 0;
    if (keeps_all && code == 0 && fsync(descriptor) != 0)
    {
        code = errno;
    }
    if (close(descriptor) != 0 && code == 0)
    {
        code = errno;
    }
    int result = !keeps_all ? 1 : 0;
    if (keeps_all && code == 0 && rename(temporary.data, target) != 0)
    {
        code = errno;
    }
    if (!keeps_all || code != 0)
    {
        unlink(temporary.data);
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
        {
            return save_in_place(path, data, length);
        }
    }
    int result = save_by_replacing(target != NULL ? target : path, data, length);
    if (result == 1)
    {
        result = save_in_place(target != NULL ? target : path, data, length);
    }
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
        {
            start++;
        }
        const char *end = start;
        while (*end != '\0' && *end != '/')
        {
            end++;
        }
        size_t length = (size_t)(end - start);
        if (length == 0 || (length == 1 && start[0] == '.'))
        {
            /* skip */
        }
        else if (length == 2 && start[0] == '.' && start[1] == '.')
        {
            if (parts.length > 0)
            {
                strlist_remove_at(&parts, parts.length - 1);
            }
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
    {
        sb_append_char(&result, '/');
    }
    strlist_free(&parts);
    return sb_take(&result);
}

char *fs_full_path(const char *path)
{
    if (path[0] == '/')
    {
        return normalize(path);
    }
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
        {
            return buffer;
        }
        free(buffer);
        if (errno != ERANGE)
        {
            return mem_strdup(".");
        }
        size *= 2;
    }
}

char *fs_executable_directory(void)
{
    char buffer[4096];
    ssize_t length = readlink("/proc/self/exe", buffer, sizeof(buffer) - 1);
    if (length <= 0)
    {
        return mem_strdup(".");
    }
    buffer[length] = '\0';
    return fs_directory_name(buffer);
}

int fs_list_directory(const char *path, int folders, StringList *names)
{
    DIR *directory = opendir(path);
    if (directory == NULL)
    {
        return 0;
    }
    struct dirent *entry;
    while ((entry = readdir(directory)) != NULL)
    {
        if (strcmp(entry->d_name, ".") == 0 || strcmp(entry->d_name, "..") == 0)
        {
            continue;
        }
        char *full = fs_join(path, entry->d_name);
        int is_folder = fs_directory_exists(full);
        free(full);
        if (is_folder == (folders != 0))
        {
            strlist_add(names, entry->d_name);
        }
    }
    closedir(directory);
    return 1;
}

int fs_is_rooted(const char *path)
{
    return path[0] == '/';
}

#endif

int fs_create_private_folder(const char *path)
{
    if (path[0] == '\0' || fs_directory_exists(path))
    {
        return 0;
    }
    char *parent = fs_directory_name(path);
    int parent_ok = strcmp(parent, path) == 0 || parent[0] == '\0' || fs_create_private_folder(parent) == 0;
    free(parent);
    if (!parent_ok)
    {
        return -1;
    }
#ifdef _WIN32
    wchar_t *wide_path = wide(path);
    BOOL ok = CreateDirectoryW(wide_path, NULL) || GetLastError() == ERROR_ALREADY_EXISTS;
    free(wide_path);
    if (!ok)
    {
        snprintf(last_error, sizeof(last_error), "cannot create %s (error %lu)", path, (unsigned long)GetLastError());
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
    wchar_t *wide_path = wide(path);
    BOOL ok = SetCurrentDirectoryW(wide_path);
    free(wide_path);
    if (!ok)
    {
        snprintf(last_error, sizeof(last_error), "Could not find a part of the path '%s'.", path);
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

int fs_replace_file(const char *from, const char *to)
{
#ifdef _WIN32
    wchar_t *wide_from = wide(from);
    wchar_t *wide_to = wide(to);
    BOOL ok = MoveFileExW(wide_from, wide_to, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH);
    free(wide_from);
    free(wide_to);
    if (!ok)
    {
        snprintf(last_error, sizeof(last_error), "cannot replace %s (error %lu)", to, (unsigned long)GetLastError());
        return -1;
    }
    return 0;
#else
    if (rename(from, to) != 0)
    {
        remember_error(errno);
        return -1;
    }
    return 0;
#endif
}

int fs_delete_file(const char *path)
{
#ifdef _WIN32
    wchar_t *wide_path = wide(path);
    BOOL ok = DeleteFileW(wide_path);
    free(wide_path);
    if (!ok && GetLastError() != ERROR_FILE_NOT_FOUND)
    {
        snprintf(last_error, sizeof(last_error), "cannot delete %s (error %lu)", path, (unsigned long)GetLastError());
        return -1;
    }
    return 0;
#else
    if (unlink(path) != 0 && errno != ENOENT)
    {
        remember_error(errno);
        return -1;
    }
    return 0;
#endif
}

char *fs_fixed_path(const char *path)
{
#ifdef _WIN32
    return fs_full_path(path);
#else
    if (fs_is_rooted(path))
    {
        return mem_strdup(path);
    }
    char *folder = fs_current_directory();
    char *fixed = fs_join(folder, path);
    free(folder);
    return fixed;
#endif
}

int fs_same_stamp(const FileStamp *a, const FileStamp *b)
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
    {
        sb_append_n(&data, buffer, count);
    }
    int failed = ferror(file);
    fclose(file);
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
    int failed = written != length;
    if (fclose(file) != 0)
    {
        failed = 1;
    }
    if (failed)
    {
        remember_error(errno != 0 ? errno : EIO);
        return -1;
    }
    return 0;
}

char *fs_join(const char *folder, const char *name)
{
    StringBuilder result;
    sb_init(&result);
    sb_append(&result, folder);
    size_t length = strlen(folder);
    if (length > 0 && !fs_is_separator(folder[length - 1]))
    {
        sb_append_char(&result, fs_separator());
    }
    sb_append(&result, name);
    return sb_take(&result);
}

const char *fs_file_name(const char *path)
{
    const char *name = path;
    for (const char *p = path; *p != '\0'; p++)
    {
        if (fs_is_separator(*p) || (fs_separator() == '\\' && *p == ':'))
        {
            name = p + 1;
        }
    }
    return name;
}

char *fs_directory_name(const char *path)
{
    const char *name = fs_file_name(path);
    size_t length = (size_t)(name - path);
    while (length > 1 && fs_is_separator(path[length - 1]))
    {
        length--;
    }
    if (length == 1 && fs_is_separator(path[0]))
    {
        return mem_strdup(fs_separator() == '/' ? "/" : "\\");
    }
    return mem_strndup(path, length);
}

char *fs_folder_of(const char *path)
{
    char *folder = fs_directory_name(path);
    size_t length = strlen(folder);
    if (length == 0 || folder[length - 1] != ':' || fs_separator() != '\\')
    {
        return folder;
    }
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

static int same_part(const char *a, size_t a_length, const char *b, size_t b_length)
{
    if (a_length != b_length)
    {
        return 0;
    }
    for (size_t i = 0; i < a_length; i++)
    {
        char x = a[i];
        char y = b[i];
        if (fs_ignores_case())
        {
            if (x >= 'A' && x <= 'Z')
            {
                x = (char)(x + 32);
            }
            if (y >= 'A' && y <= 'Z')
            {
                y = (char)(y + 32);
            }
        }
        if (x != y)
        {
            return 0;
        }
    }
    return 1;
}

/* Splits a path into its parts (start offsets and lengths). */
static int split_parts(const char *path, int *starts, int *lengths, int capacity)
{
    int count = 0;
    int i = 0;
    while (path[i] != '\0' && count < capacity)
    {
        while (fs_is_separator(path[i]))
        {
            i++;
        }
        if (path[i] == '\0')
        {
            break;
        }
        int start = i;
        while (path[i] != '\0' && !fs_is_separator(path[i]))
        {
            i++;
        }
        starts[count] = start;
        lengths[count] = i - start;
        count++;
    }
    return count;
}

/* Finds the next part of a path at *cursor, skipping separators; returns 0 at the end of the path. */
static int next_part(const char **cursor, const char **start, size_t *length)
{
    const char *p = *cursor;
    while (fs_is_separator(*p))
    {
        p++;
    }
    if (*p == '\0')
    {
        *cursor = p;
        return 0;
    }
    *start = p;
    while (*p != '\0' && !fs_is_separator(*p))
    {
        p++;
    }
    *length = (size_t)(p - *start);
    *cursor = p;
    return 1;
}

int fs_is_inside(const char *folder, const char *path)
{
    if (!fs_is_rooted(folder) || !fs_is_rooted(path))
    {
        return 0;
    }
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
        {
            return 0;
        }
    }
    return next_part(&path_cursor, &path_part, &path_length);
}

/* True for a folder with nothing above it: "/" or "\\", and on Windows "C:" or a share "\\\\server\\share". */
static int is_root_folder(const char *folder, size_t length)
{
    if (length == 0 || (length == 1 && fs_is_separator(folder[0])))
    {
        return 1;
    }
    if (fs_separator() != '\\')
    {
        return 0;
    }
    if (length == 2 && folder[1] == ':')
    {
        return 1;
    }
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
    return 0;
}

/* The length of `folder` without the separators at its end; a separator alone stays. */
static size_t length_without_last_separators(const char *folder)
{
    size_t length = strlen(folder);
    while (length > 1 && fs_is_separator(folder[length - 1]))
    {
        length--;
    }
    return length;
}

int fs_is_root(const char *folder)
{
    return folder[0] != '\0' && is_root_folder(folder, length_without_last_separators(folder));
}

char *fs_parent_folder(const char *folder)
{
    size_t length = length_without_last_separators(folder);
    if (is_root_folder(folder, length))
    {
        return NULL;
    }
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
    {
        common++;
    }
    if (common == 0 && fs_separator() == '\\')
    {
        return mem_strdup(path); /* different drives */
    }
    StringBuilder result;
    sb_init(&result);
    for (int i = common; i < folder_count; i++)
    {
        if (result.length > 0)
        {
            sb_append_char(&result, fs_separator());
        }
        sb_append(&result, "..");
    }
    for (int i = common; i < path_count; i++)
    {
        if (result.length > 0)
        {
            sb_append_char(&result, fs_separator());
        }
        sb_append_n(&result, path + path_starts[i], (size_t)path_lengths[i]);
    }
    if (result.length == 0)
    {
        sb_append_char(&result, '.');
    }
    return sb_take(&result);
}
